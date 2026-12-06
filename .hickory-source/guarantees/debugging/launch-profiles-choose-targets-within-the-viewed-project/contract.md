<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Launch profiles choose targets within the viewed project

For authors launching programs from an editor gutter.

Given a Debug gesture beside displayed source, Hickory resolves the latest
compatible atomic project before discovering launch profiles. The viewed file
remains the breakpoint coordinate space; a selected application's entry point
may be another file. Definition-only library modules are not automatically
applications. Discovery reads project inputs without running them.

Run and Debug have separate controls beside the same launchable source. A
matching application starts directly. If selection is ambiguous, the same
floating controls offer the profiles available for the requested action. Both
operations check the saved source and selected profile fingerprint. Run opens a
terminal with the program's input, output and process controls. Debug adds
breakpoints and paused-state inspection.

The existing requirement is retained. Its original detail is below; implementation evidence has not been renewed merely by reorganizing it.

## Focused launch evidence

The browser workbook test invokes Run from the same Python fence where Debug
pauses. It checks that Run opens the terminal, mirrors stderr beneath the fence
and leaves the authored source intact. Browser component tests check matching
target resolution, a Run-only picker and refusal after source edits. The Android
controller test checks the saved source and profile fingerprint on the terminal
request and keeps the debugger idle.

## Read the detailed requirements

- [Requirements 1](requirements/01.md)


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Retain the existing requirement without inferring new intent. Separate evidence history and retain follow-up paragraphs for review; no new implementation verification is claimed.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.


## Read the retained requirement detail

- [Requirement detail](requirements/01.md)
<storycode:include file="requirements/01.md" />

## Implementation

[Physical and constructed launch inputs](../../../mechanisms/crates/hickory-cli/src/launch_inventory.rs.md) share read-only provider facts while retaining their own path rules.

<a id="output-3b3668793103"></a>
## `apps/web/src/debug/plainDebugHosts.test.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Choose a launch without replacing the editor being read](../debug-controls-preserve-editor-space/contract.md), [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-3b3668793103-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-3b3668793103-expression_statement">
import { act, cleanup, renderHook } from "@testing-library/react";
import { afterEach, expect, it, vi } from "vitest";
import { publishPausedElsewhere, resetPausedElsewhere } from "../lib/pausedElsewhere";
import { IDLE_SESSION } from "./useDebugger";
import { isWorkspaceSource,plainDebugOwner,hasActivePlainDebugSession,retirePlainDebugIdentity, resetPlainDebugHosts, useFollowingDebugSession, usePublishDebugSession } from "./plainDebugHosts";

afterEach(()=>{cleanup();resetPlainDebugHosts();resetPausedElsewhere();});
</storycode:copy>
<a id="f-3b3668793103-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-3b3668793103-expression_statement-2">
it("keeps execution controls in a callee while stepping and running, including document-owned sessions",()=>{
  const step=vi.fn(),stop=vi.fn(),jumpTo=vi.fn(),runTo=vi.fn(),setSourceBreakpoints=vi.fn();
  const debug={...IDLE_SESSION,status:"paused" as const,step,stop,jumpTo,runTo,setSourceBreakpoints,pausedLine:null,
    frames:[{id:1,name:"helper",source:"helpers.py",source_line:2,in_document:false,line:null}]};
  const callee={...IDLE_SESSION,breakpoints:[{line:2,state:"bound" as const}]};
  const hook=renderHook(({session})=>{
    usePublishDebugSession("project.md",session);
    usePublishDebugSession("helpers.py",callee);
    return useFollowingDebugSession("helpers.py");
  },{initialProps:{session:debug as typeof IDLE_SESSION}});
  act(()=>publishPausedElsewhere("project.md",{path:"helpers.py",line:2}));
  expect(hook.result.current?.status).toBe("paused");
  expect(hook.result.current?.pausedLine).toBe(2);
  hook.result.current?.step("in");expect(step).toHaveBeenCalledWith("in");
  expect(setSourceBreakpoints).toHaveBeenCalledWith("hick:///helpers.py",callee.breakpoints);
  hook.result.current?.toggleBreakpoint(4);
  expect(setSourceBreakpoints).toHaveBeenLastCalledWith("hick:///helpers.py",[{line:2,state:"bound"},{line:4,state:"pending"}]);
  hook.result.current?.jumpTo(2);hook.result.current?.runTo(2);
  expect(jumpTo).not.toHaveBeenCalled();expect(runTo).not.toHaveBeenCalled();
  act(()=>publishPausedElsewhere("project.md",null));
  hook.rerender({session:{...debug,status:"running"}});
  expect(hook.result.current?.status).toBe("running");
  hook.result.current?.stop();expect(stop).toHaveBeenCalledOnce();
  hook.rerender({session:{...debug,status:"finished"}});
  expect(hook.result.current?.status).toBe("idle");
});
</storycode:copy>
<a id="f-3b3668793103-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-3b3668793103-expression_statement-3">
it("never opens a captured URI as a workspace-relative filename",()=>{
  expect(isWorkspaceSource("helpers.py")).toBe(true);
  expect(isWorkspaceSource("hick-project:///capture/helpers.py")).toBe(false);
  expect(isWorkspaceSource("/tmp/helpers.py")).toBe(false);
});

</storycode:copy>
<a id="f-3b3668793103-expression_statement-4"></a>
### `expression_statement`

<storycode:copy id="f-3b3668793103-expression_statement-4">
it("includes cleared file sets when collecting saved breakpoints for another launch",()=>{
  const start=vi.fn();
  const root={...IDLE_SESSION,start,sourceBreakpoints:{"hick:///helpers.py":[{line:2,state:"bound" as const}]}};
  const helper={...IDLE_SESSION,breakpoints:[]};
  const hook=renderHook(()=>{
    usePublishDebugSession("app.py",root);usePublishDebugSession("helpers.py",helper);
    return useFollowingDebugSession("app.py");
  });
  act(()=>hook.result.current?.start());
  expect(start).toHaveBeenCalledWith(undefined,{"hick:///helpers.py":[]},undefined,undefined,{});
});

</storycode:copy>
<a id="f-3b3668793103-expression_statement-5"></a>
### `expression_statement`

<storycode:copy id="f-3b3668793103-expression_statement-5">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
it("carries standing library breakpoints into a different compatible capture and preserves clearing",async()=>{
  const {acquireCapturedContext,capturedSourceKey}=await import("../lib/capturedContexts");
  const {rememberBreakpointPreferences}=await import("./breakpointPreferences");
  // Registration is exercised separately by capturedContexts.test; here use
  // the API mock to supply two native identities for different complete trees.
  const client=await import("../api/client");
  let count=0;
  const spy=vi.spyOn(client,"request").mockImplementation(async method=>method==="POST"?{id:`prefs${++count}`,uri:`hick-project:///prefs${count}/`,workspace:"/preferences-test"}:undefined);
  const entries=(value:number)=>({"app.py":{bytes:[value]},"library.py":{bytes:[100,101,102]}});
  const first=await acquireCapturedContext(entries(1),"project"),second=await acquireCapturedContext(entries(2),"project");
  const key=capturedSourceKey(`${first.uri}library.py`);
  const start=vi.fn();
  const session={...IDLE_SESSION,start};
  const hook=renderHook(()=>{usePublishDebugSession(`${second.uri}app.py`,session);return useFollowingDebugSession(`${second.uri}app.py`);});
  try {
    act(()=>rememberBreakpointPreferences(key,[{line:1,state:"pending",condition:"x > 0"}]));
    act(()=>hook.result.current?.start(undefined,{},undefined,{id:"app",fingerprint:"f"}));
    expect(start).toHaveBeenLastCalledWith(undefined,{[`${second.uri}library.py`]:[{line:1,state:"pending",condition:"x > 0",hit_condition:undefined,log_message:undefined}]},undefined,{id:"app",fingerprint:"f"},{});
    act(()=>rememberBreakpointPreferences(key,[]));
    act(()=>hook.result.current?.start());
    expect(start).toHaveBeenLastCalledWith(undefined,{[`${second.uri}library.py`]:[]},undefined,undefined,{});
  } finally {hook.unmount();first.release();second.release();spy.mockRestore();}
});

it("pins active launches to retained buffer identity through moves, swaps and reused spellings",()=>{
 const first={},second={},fresh={},stop=vi.fn(),foreignStop=vi.fn(),frame={id:0,name:"main",source:"old.py",line:1,source_line:1,in_document:true,source_hash:"a".repeat(64)};
 const a=plainDebugOwner("old.py",first),b=plainDebugOwner("other.py",second);const debug={...IDLE_SESSION,status:"paused" as const,stop,frames:[frame],selectedFrame:0};
 const foreign={...IDLE_SESSION,status:"running" as const,stop:foreignStop};
 const hook=renderHook(({path,other,session})=>{usePublishDebugSession(a.id,session);usePublishDebugSession(b.id,foreign);return [useFollowingDebugSession(path,undefined,first),useFollowingDebugSession(other,undefined,second)];},{initialProps:{path:"old.py",other:"other.py",session:debug as typeof IDLE_SESSION}});
 hook.rerender({path:"other.py",other:"old.py",session:debug});expect(plainDebugOwner("other.py",first)).toBe(a);expect(plainDebugOwner("old.py",second)).toBe(b);expect(hook.result.current[0]?.frames[0]).toBe(frame);expect(frame.source).toBe("old.py");
 act(()=>publishPausedElsewhere(b.id,{path:"other.py",line:99}));hook.result.current[0]?.stop();expect(stop).toHaveBeenCalledOnce();expect(foreignStop).not.toHaveBeenCalled();
 const reused=plainDebugOwner("old.py",fresh);expect(reused.id).not.toBe(a.id);expect(reused.id).not.toBe(b.id);expect(hasActivePlainDebugSession(first)).toBe(true);expect(retirePlainDebugIdentity(first)).toBe(false);
 hook.rerender({path:"other.py",other:"old.py",session:{...debug,status:"finished"}});expect(plainDebugOwner("other.py",first).id).not.toBe(a.id);expect(hasActivePlainDebugSession(first)).toBe(false);expect(retirePlainDebugIdentity(first)).toBe(true);expect(plainDebugOwner("old.py",first).id).not.toBe(a.id);
});
</storycode:copy>

### Assemble `apps/web/src/debug/plainDebugHosts.test.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/plainDebugHosts.test.tsx"><storycode:paste select="#f-3b3668793103-expression_statement"/><storycode:paste select="#f-3b3668793103-expression_statement-2"/><storycode:paste select="#f-3b3668793103-expression_statement-3"/><storycode:paste select="#f-3b3668793103-expression_statement-4"/><storycode:paste select="#f-3b3668793103-expression_statement-5"/></storycode:file>

<a id="output-238f66c701b0"></a>
## `apps/web/src/debug/plainDebugHosts.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [A Plain File Has The Same Debugger A Document Has](../a-plain-file-has-the-same-debugger/contract.md), [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-238f66c701b0-isWorkspaceSource"></a>
### `isWorkspaceSource`

<storycode:copy id="f-238f66c701b0-isWorkspaceSource">
import { capturedFiles, capturedSourceKey } from "../lib/capturedContexts";
import { breakpointPreferences, rememberBreakpointPreferences, subscribeBreakpointPreferences } from "./breakpointPreferences";
import { LaunchProfiles } from "./launchProfiles";
// Where a plain file's debug session lives: above its pane.
//
// Only the active tab of a pane is rendered, so a plain file's pane
// unmounts the moment another tab is fronted — and a session held in that
// pane's own state would die with it. Found in a real browser: stepping
// from `app.py` into `helpers.py` opened the callee's tab, which unmounted
// the caller's pane, which stopped the session it had just stepped. A
// document does not have this problem because its session lives in the
// workspace's registry; this is the same move for plain files.
//
// A HOST is a component with no DOM that owns one `useWorkspaceDebugger`
// per path and publishes the session it holds into a store the pane reads.
// Hosts are mounted by the workspace (`<PlainDebugHosts />`) for every path
// a pane has asked for, and are never unmounted while the workspace lives:
// each is one hook, and a session that outlives its tab is the point.
//
// The host also publishes "paused elsewhere" (lib/pausedElsewhere.ts) —
// the fact belongs to the session, not to whichever pane happens to be on
// screen.

import { ProjectDebugSurface } from "./projectDebugSurface";
import { useEffect, useMemo, useRef, useSyncExternalStore } from "react";
import { clearPreferredDebugSurface, revealPreferredDebugLocation } from "./preferredDebugLocation";
import { isDebuggable } from "./languages";
import { languageFromPath } from "../editor/languages";

import { openCapturedLocation } from "../lib/revealLine";
import { openCapturedCode } from "../lib/capturedCode";
import { retainCapturedContext } from "../lib/capturedContexts";
import { publishPausedElsewhere, usePausedElsewhere } from "../lib/pausedElsewhere";
import type { DebugSession } from "./useDebugger";
import { useWorkspaceDebugger } from "./useDebugger";
import {savedDebugSources,type DebugSourceCapability} from "./SourceGuards";
import {documentUri,capturedDocumentUri} from "../lsp/documentUri";

/** Whether a frame's source is a file in the folder the app opened. */
export function isWorkspaceSource(source: string | null | undefined): source is string {
  return !!source && !/^[A-Za-z][A-Za-z0-9+.-]*:/.test(source) && !/^([A-Za-z]:)?[\\/]/.test(source);
}

</storycode:copy>
<a id="f-238f66c701b0-wanted"></a>
### `wanted`

A source path is an address, while a retained buffer is the editor identity. Simple editors supply that identity: a live host pins its launch URI across rename, swap and deletion, and a newly opened buffer at the old spelling gets an independent host. Once execution is inactive, a relocated buffer may acquire a new host for its current address; no running snapshot is relabeled or relaunched. Legacy rich readers still use their existing path owner.

The paths that want a host, and the session each host currently holds.

<storycode:copy id="f-238f66c701b0-wanted">
// The paths that want a host, and the session each host currently holds.
interface PlainHost {readonly id:string;readonly path:string;readonly identity?:object;launchCurrent?:()=>boolean;source?:DebugSourceCapability}
let wanted: readonly PlainHost[] = [];
let bufferHosts=new WeakMap<object,PlainHost>();
const liveDebug=(debug:DebugSession|undefined|null)=>!!debug&&(debug.isActive?.()??["starting","running","paused","unconfirmed","stopping"].includes(debug.status));
/** The retained buffer owns its running launch, even when its current address changes. */
export function plainDebugOwner(path:string,identity?:object):PlainHost {
 if(!identity)return {id:path,path};
 const held=bufferHosts.get(identity);
 if(held&&(held.path===path||liveDebug(sessions.get(held.id))))return held;
 const next={id:`plain-buffer:${crypto.randomUUID()}`,path,identity};bufferHosts.set(identity,next);return next;
}
export function hasActivePlainDebugSession(identity:object):boolean {const owner=bufferHosts.get(identity);return !!owner&&liveDebug(sessions.get(owner.id));}
/** Explicit copied-source retirement revokes its idle UI actor, never a live launch. */
export function retirePlainDebugIdentity(identity:object):boolean {
 const ids=new Set(wanted.filter(host=>host.identity===identity).map(host=>host.id)),owner=bufferHosts.get(identity);if(owner)ids.add(owner.id);
 if([...ids].some(id=>liveDebug(sessions.get(id))))return false;
 bufferHosts.delete(identity);wanted=wanted.filter(host=>!ids.has(host.id));for(const id of ids){sessions.delete(id);publishPausedElsewhere(id,null);clearPreferredDebugSurface(id);}emit();return true;
}
</storycode:copy>
<a id="f-238f66c701b0-sessions"></a>
### `sessions`

<storycode:copy id="f-238f66c701b0-sessions">
const sessions = new Map<string, DebugSession>();
</storycode:copy>
<a id="f-238f66c701b0-listeners"></a>
### `listeners`

<storycode:copy id="f-238f66c701b0-listeners">
const listeners = new Set<() => void>();
let sessionRevision=0;

</storycode:copy>
<a id="f-238f66c701b0-emit"></a>
### `emit`

<storycode:copy id="f-238f66c701b0-emit">
function emit() {
  sessionRevision++;
  for (const listener of listeners) listener();
}

</storycode:copy>
<a id="f-238f66c701b0-subscribe"></a>
### `subscribe`

<storycode:copy id="f-238f66c701b0-subscribe">
function subscribe(listener: () => void): () => void {
  listeners.add(listener);
  return () => listeners.delete(listener);
}

/** Reading adapters retain an owner id, never look up a later session by spelling. */
export const subscribePlainDebugSessions=(listener:()=>void)=>subscribe(listener);
export const plainDebugSessionsSnapshot=()=>sessionRevision;
export function readPlainDebugOwner(owner:string):DebugSession|null{return sessions.get(owner)??null;}
export function readPlainDebugBuffer(identity:object):{owner:string;debug:DebugSession}|null {const host=bufferHosts.get(identity),debug=host&&sessions.get(host.id);return host&&debug?{owner:host.id,debug}:null;}

</storycode:copy>
<a id="f-238f66c701b0-ensurePlainDebugHost"></a>
### `ensurePlainDebugHost`

Ask for a host for `path`. Idempotent; hosts are never removed.

<storycode:copy id="f-238f66c701b0-ensurePlainDebugHost">
/** Ask for a host for `path`. Idempotent; hosts are never removed. */
export function ensurePlainDebugHost(value: string|PlainHost): void {
  const host=typeof value==='string'?{id:value,path:value}:value;
  if (wanted.some(held=>held.id===host.id)) return;
  wanted = [...wanted, host];
  emit();
}

</storycode:copy>
<a id="f-238f66c701b0-wantedPaths"></a>
### `wantedPaths`

<storycode:copy id="f-238f66c701b0-wantedPaths">
function wantedPaths(): readonly PlainHost[] {
  return wanted;
}

</storycode:copy>
<a id="f-238f66c701b0-usePlainDebugSession"></a>
### `usePlainDebugSession`

The session for `path`, or null until its host has mounted.

<storycode:copy id="f-238f66c701b0-usePlainDebugSession">
/** The session for `path`, or null until its host has mounted. */
export function usePlainDebugSession(path: string,identity?:object,launchCurrent?:()=>boolean,source?:DebugSourceCapability): DebugSession | null {
  const owner=plainDebugOwner(path,identity);
  if(source)owner.source=source;
  if(identity)owner.launchCurrent=()=>owner.path===path&&(launchCurrent?.()??true);
  useEffect(() => { if (path) ensurePlainDebugHost(owner); }, [owner.id,owner.path]);
  return useSyncExternalStore(
    subscribe,
    () => sessions.get(owner.id) ?? null,
    () => null,
  );
}

</storycode:copy>
<a id="f-238f66c701b0-resetPlainDebugHosts"></a>
### `resetPlainDebugHosts`

<storycode:copy id="f-238f66c701b0-resetPlainDebugHosts">
/** Test seam. */
export function resetPlainDebugHosts(): void {
  wanted = [];bufferHosts=new WeakMap();
  sessions.clear();
  emit();
}

</storycode:copy>
<a id="f-238f66c701b0-Host"></a>
### `Host`

<storycode:copy id="f-238f66c701b0-Host">
function Host({ host }: {host:PlainHost}) {
  const {path,id}=host;
  const access=useMemo<DebugSourceCapability>(()=>({read:uri=>{
    if(uri===documentUri(path)&&host.source)return host.source.read(uri);
    const held=wanted.find(item=>documentUri(item.path)===uri&&item.source);return held?.source?.read(uri)??savedDebugSources.read(uri);
  },subscribe:listener=>host.source?.subscribe?.(listener)??(()=>{})}),[host,path]);
  const debug = useWorkspaceDebugger(path,id,()=>host.launchCurrent?.()??true,access);
  useEffect(() => {
    sessions.set(id, debug);
    emit();
  }, [id, debug]);

  const active = ["starting", "running", "paused", "unconfirmed", "stopping"].includes(debug.status);
  useEffect(() => {
    if (active) return retainCapturedContext(path);
  }, [path, active]);

  // Where this session is paused when that is another file of the folder:
  // say so, and open that file, the way stepping into a callee in another
  // file opens it in any IDE. Cleared the moment the program moves on or
  // the session ends; only this owner can clear what it published.
  useEffect(() => {
    const top = debug.frames[0],captured=top&&debug.captureFrame?.(top.id);
    if (["idle", "finished", "failed"].includes(debug.status)) clearPreferredDebugSurface(id);
    if (debug.status === "paused" && top && captured?.current() && revealPreferredDebugLocation(id, top)) {
      publishPausedElsewhere(id, top.source && typeof top.source_line === "number" ? {path:top.source,line:top.source_line} : null);
      return;
    }
    if (
      debug.status === "paused" &&
      top &&captured?.current()&&
      !top.in_document &&
      (top.source?.startsWith("hick-project:///") || isWorkspaceSource(top.source)) &&
      typeof top.source_line === "number"
    ) {
      publishPausedElsewhere(id, { path: top.source!, line: top.source_line });
      if (top.source!.startsWith("hick-project:///")) {
        void openCapturedCode({uri:top.source!,range:{start:{line:top.source_line,character:0},end:{line:top.source_line,character:0}}}, id,captured.current).catch(() => {});
      } else openCapturedLocation(top.source!,top.source_line+1,top.source_hash??null,captured.current,top.source_reference);
    } else {
      publishPausedElsewhere(id, null);
    }
  }, [debug.status, debug.frames, path,id]);
  return <ProjectDebugSurface owner={id} debug={debug}/>;
}

</storycode:copy>
<a id="f-238f66c701b0-PlainDebugHosts"></a>
### `PlainDebugHosts`

Mount once, in the workspace: one host per path a pane has asked for.

<storycode:copy id="f-238f66c701b0-PlainDebugHosts">
/** Mount once, in the workspace: one host per path a pane has asked for. */
export function PlainDebugHosts() {
  const paths = useSyncExternalStore(subscribe, wantedPaths, wantedPaths);
  return (
    <>
      <LaunchProfiles />
      {paths.map((host) => (
        <Host key={host.id} host={host} />
      ))}
    </>
  );
}

</storycode:copy>
<a id="f-238f66c701b0-usePublishDebugSession"></a>
### `usePublishDebugSession`

Let document-owned sessions participate in the same cross-file controls.

<storycode:copy id="f-238f66c701b0-usePublishDebugSession">
/** Let document-owned sessions participate in the same cross-file controls. */
export function usePublishDebugSession(owner: string, debug: DebugSession) {
  useEffect(() => { if (owner) { sessions.set(owner, debug); emit(); } }, [owner, debug]);
  useEffect(() => () => { if (owner) { sessions.delete(owner); emit(); } }, [owner]);
}

</storycode:copy>
<a id="f-238f66c701b0-useFollowingDebugSession"></a>
### `useFollowingDebugSession`

Borrow execution controls from the session that opened this callee.

<storycode:copy id="f-238f66c701b0-useFollowingDebugSession">
/** Borrow execution controls from the session that opened this callee. */
export function useFollowingDebugSession(path: string, explicitOwner?: string,identity?:object,launchCurrent?:()=>boolean,sourceCapability?:DebugSourceCapability): DebugSession | null {
  const own = usePlainDebugSession(path,identity,launchCurrent,sourceCapability);
  const ownId=plainDebugOwner(path,identity).id;
  const key=capturedSourceKey(path);
  const saved=useSyncExternalStore(subscribeBreakpointPreferences,()=>breakpointPreferences(key),()=>undefined);
  const ownRef=useRef(own);ownRef.current=own;
  const ownActive=liveDebug(own);
  useEffect(()=>{if(saved && ownRef.current && !ownActive)ownRef.current.replaceBreakpoints(saved,key??undefined);},[saved,key,!!own,ownActive]);
  const elsewhere = usePausedElsewhere();
  const followed = useRef({path, owner:explicitOwner});
  if (followed.current.path !== path) followed.current = {path, owner:explicitOwner};
  if (explicitOwner) followed.current.owner = explicitOwner;
  if (!ownActive&&elsewhere?.path === path) followed.current.owner = elsewhere.owner;
  const borrowed = useSyncExternalStore(subscribe, () => sessions.get(followed.current.owner ?? "") ?? null, () => null);
  const source = documentUri(path);
  const active = borrowed && ["paused","running"].includes(borrowed.status) && followed.current.owner !== path;
  useEffect(()=> {
    if (!active || !own || !borrowed) return;
    const held = borrowed.sourceBreakpoints[source];
    if (held && held !== own.breakpoints) own.replaceBreakpoints(held);
    else if (!held && own.breakpoints.length) borrowed.setSourceBreakpoints(source,own.breakpoints);
  },[active,borrowed,source,own]);
  const direct = useMemo(()=>own ? {...own,start:(program?:string, sources: Record<string, import("./useDebugger").HeldBreakpoint[]> = {}, project?: string, profile?: import("./launchProfiles").LaunchSelection)=> {
    const captured = /^hick-project:\/\/\/[^/]+\//.exec(path)?.[0];
    const initial = Object.fromEntries([...sessions].filter(([owner])=>owner!==ownId).map(([owner,session])=>[wanted.find(host=>host.id===owner)?.path??owner,session] as const).filter(([other])=>other!==path &&
      isDebuggable(languageFromPath(other), other) && (captured ? other.startsWith(captured) : isWorkspaceSource(other)))
      .map(([other,session])=>[documentUri(other),session.breakpoints]));
    if(captured)for(const file of capturedFiles(path)) {
      const uri=capturedDocumentUri(captured,file), held=breakpointPreferences(capturedSourceKey(uri));
      if(uri!==path && held)initial[uri]=held;
    }
    // Only model-captured intentions can cross controller boundaries. A legacy
    // path/line preference remains readable but cannot borrow this launch's bytes.
    const origins=Object.assign({},...[...sessions].filter(([owner])=>owner!==ownId).map(([,session])=>session.capturedBreakpointIntents?.()??{}));
    own.start(program,{...initial,...sources},project,profile,origins);
  }} : null,[own,path,ownId]);
  if (ownActive||!borrowed || !["starting", "running", "paused", "unconfirmed", "stopping"].includes(borrowed.status) || followed.current.owner === ownId) return preferences(direct,key);
  const frame = borrowed.frames.find(f => f.source === path);
  const pausedLine = frame?.source_line ?? (elsewhere?.path === path ? elsewhere.line : null);
  const breakpoints = borrowed.sourceBreakpoints[source] ?? own?.breakpoints ?? [];
  return preferences({ ...borrowed, pausedLine, program: borrowed.program ?? followed.current.owner ?? null,
    // These protocol verbs address the launch file, not the viewed callee.
    // Never send a callee's line number as a line in the launch file.
    capabilities: borrowed.capabilities ? {...borrowed.capabilities, goto_targets:false,run_to:false} : null,
    jumpTo: () => {}, runTo: () => {},
    frames: borrowed.frames.map(f => ({ ...f, in_document: f.source === path, line: f.source === path ? (f.source_line ?? null) : null })),
    breakpoints,
    start: own?.start ?? (() => {}),
    toggleBreakpoint: line => borrowed.setSourceBreakpoints(source,breakpoints.some(bp=>bp.line===line)
      ? breakpoints.filter(bp=>bp.line!==line) : [...breakpoints,{line,state:"pending"}]),
    setBreakpointCondition: (line,patch) => borrowed.setSourceBreakpoints(source,breakpoints.map(bp=>bp.line===line?{...bp,...patch}:bp)),
  },key);
}

</storycode:copy>
<a id="f-238f66c701b0-preferences"></a>
### `preferences`

<storycode:copy id="f-238f66c701b0-preferences">
function preferences(debug:DebugSession|null,key:string|null):DebugSession|null {
  if(!debug || !key)return debug;
  return {...debug,toggleBreakpoint:line=>{
    const next=debug.breakpoints.some(bp=>bp.line===line)?debug.breakpoints.filter(bp=>bp.line!==line):[...debug.breakpoints,{line,state:"pending" as const}];
    rememberBreakpointPreferences(key,next);debug.toggleBreakpoint(line);
  },setBreakpointCondition:(line,patch)=>{
    rememberBreakpointPreferences(key,debug.breakpoints.map(bp=>bp.line===line?{...bp,...patch}:bp));
    debug.setBreakpointCondition(line,patch);
  }};
}
</storycode:copy>

### Assemble `apps/web/src/debug/plainDebugHosts.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/plainDebugHosts.tsx"><storycode:paste select="#f-238f66c701b0-isWorkspaceSource"/><storycode:paste select="#f-238f66c701b0-wanted"/><storycode:paste select="#f-238f66c701b0-sessions"/><storycode:paste select="#f-238f66c701b0-listeners"/><storycode:paste select="#f-238f66c701b0-emit"/><storycode:paste select="#f-238f66c701b0-subscribe"/><storycode:paste select="#f-238f66c701b0-ensurePlainDebugHost"/><storycode:paste select="#f-238f66c701b0-wantedPaths"/><storycode:paste select="#f-238f66c701b0-usePlainDebugSession"/><storycode:paste select="#f-238f66c701b0-resetPlainDebugHosts"/><storycode:paste select="#f-238f66c701b0-Host"/><storycode:paste select="#f-238f66c701b0-PlainDebugHosts"/><storycode:paste select="#f-238f66c701b0-usePublishDebugSession"/><storycode:paste select="#f-238f66c701b0-useFollowingDebugSession"/><storycode:paste select="#f-238f66c701b0-preferences"/></storycode:file>

<a id="output-75fab5522700"></a>
## `apps/web/src/debug/projectDebugSurface.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-75fab5522700-ComparisonSurface"></a>
### `ComparisonSurface`

<storycode:copy id="f-75fab5522700-ComparisonSurface">
import { useId, useRef } from "react";
import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import { useUiReading } from "../lib/uiReading";
import type { UiOutcome } from "../lib/uiActions";
import { useEffect, useState, useSyncExternalStore } from "react";
import { EditorView } from "@codemirror/view";
import type { ProjectEntry } from "../editor/hickLang";
import type { Frame } from "./client";
import type { DebugSession } from "./useDebugger";
import { preferProjectDebugSurface, revealPreferredDebugLocation } from "./preferredDebugLocation";
import { projectFrameOffset } from "./projectFrameOffset";
import { parseHickDoc } from "../editor/hickDoc";
import { isRendered } from "../editor/rendered";
import { revealLine, setPausedLine } from "./cmDebug";
import { openLocation } from "../lib/revealLine";
import { openCapturedCode } from "../lib/capturedCode";
import { PromptPanel, usePrompt } from "../components/PromptPanel";
import { DebugStrip } from "./DebugStrip";

interface ComparisonSurface {view:EditorView;source:string;outer?:EditorView}
</storycode:copy>
<a id="f-75fab5522700-comparisons"></a>
### `comparisons`

<storycode:copy id="f-75fab5522700-comparisons">
const comparisons=new Map<string,Set<ComparisonSurface>>();
</storycode:copy>
<a id="f-75fab5522700-registerCapturedComparison"></a>
### `registerCapturedComparison`

<storycode:copy id="f-75fab5522700-registerCapturedComparison">
export function registerCapturedComparison(uri:string,view:EditorView,source:string,outer?:EditorView):()=>void {
  const entry={view,source,outer}, all=comparisons.get(uri) ?? new Set<ComparisonSurface>();
  all.add(entry);comparisons.set(uri,all);
  return ()=>{all.delete(entry);if(!all.size)comparisons.delete(uri);};
}
</storycode:copy>
<a id="f-75fab5522700-revealComparison"></a>
### `revealComparison`

<storycode:copy id="f-75fab5522700-revealComparison">
function revealComparison(frame:Frame,outer:EditorView):boolean {
  if(!frame.source || !Number.isInteger(frame.source_line) || frame.source_line!<0)return false;
  for(const surface of comparisons.get(frame.source) ?? []) {
    const view=surface.view;
    if(surface.outer!==outer || !view.dom.isConnected || !view.dom.getClientRects().length
        || view.state.doc.toString()!==surface.source || frame.source_line!>=view.state.doc.lines)continue;
    view.dispatch({effects:setPausedLine.of(frame.source_line!)});revealLine(view,frame.source_line!);return true;
  }
  return false;
}

</storycode:copy>
<a id="f-75fab5522700-Surface"></a>
### `Surface`

<storycode:copy id="f-75fab5522700-Surface">
interface Surface { view: EditorView; entry: string; source: string; path?: string; codeView?: EditorView | null; codeUri?: string; codeText?: string; frame?: Frame }
</storycode:copy>
<a id="f-75fab5522700-locations"></a>
### `locations`

<storycode:copy id="f-75fab5522700-locations">
const locations = new Map<string, Surface>();
</storycode:copy>
<a id="f-75fab5522700-listeners"></a>
### `listeners`

<storycode:copy id="f-75fab5522700-listeners">
const listeners = new Set<() => void>();
</storycode:copy>
<a id="f-75fab5522700-version"></a>
### `version`

<storycode:copy id="f-75fab5522700-version">
let version = 0;
</storycode:copy>
<a id="f-75fab5522700-subscribe"></a>
### `subscribe`

<storycode:copy id="f-75fab5522700-subscribe">
const subscribe = (fn: () => void) => { listeners.add(fn); return () => { listeners.delete(fn); }; };
</storycode:copy>
<a id="f-75fab5522700-emit"></a>
### `emit`

<storycode:copy id="f-75fab5522700-emit">
const emit = () => { version++; for (const listener of listeners) listener(); };
</storycode:copy>
<a id="f-75fab5522700-useSurface"></a>
### `useSurface`

<storycode:copy id="f-75fab5522700-useSurface">
function useSurface(owner: string) {
  useSyncExternalStore(subscribe, () => version, () => 0);
  return locations.get(owner);
}
</storycode:copy>
<a id="f-75fab5522700-preferCapturedLiterateSurface"></a>
### `preferCapturedLiterateSurface`

<storycode:copy id="f-75fab5522700-preferCapturedLiterateSurface">
export function preferCapturedLiterateSurface(owner: string, prefix: string, entries: ProjectEntry[], surface: Surface) {
  preferProjectDebugSurface(owner, frame => {
    surface.frame = frame;
    const outer = surface.view;
    const code = surface.codeView;
    if (code?.dom.isConnected && code.dom.getClientRects().length && frame.source===surface.codeUri
        && code.state.doc.toString()===surface.codeText && typeof frame.source_line==="number") {
      code.dispatch({effects:setPausedLine.of(frame.source_line)});
      revealLine(code,frame.source_line);
      return true;
    }
    if(revealComparison(frame,outer))return true;
    const at = projectFrameOffset(prefix, entries, surface.entry, surface.source, frame);
    if (at !== null && (!outer.dom.isConnected || !outer.dom.getClientRects().length) && surface.path) {
      openLocation(surface.path, surface.source.slice(0,at).split("\n").length);
      if (!outer.dom.isConnected) return true;
    }
    if (!outer.dom.isConnected || outer.state.doc.toString() !== surface.source) return false;
    if (at === null) { outer.dispatch({effects:setPausedLine.of(null)}); return false; }
    const block = parseHickDoc(surface.source).blocks.filter(b => b.from <= at && at < b.to).sort((a,b) => (a.to-a.from)-(b.to-b.from))[0];
    if (block && isRendered(outer.state, block.from)) {
      outer.dispatch({effects:[setPausedLine.of(null), EditorView.scrollIntoView(block.from,{y:"center"})]});
      return true;
    }
    const line = outer.state.doc.lineAt(at).number - 1;
    outer.dispatch({effects:setPausedLine.of(line)});
    revealLine(outer, line);
    return true;
  }, () => {
    if (surface.view.dom.isConnected) surface.view.dispatch({effects:setPausedLine.of(null)});
    locations.delete(owner); emit();
  });
  locations.set(owner, surface); emit();
}

</storycode:copy>
<a id="f-75fab5522700-bindProjectDebugView"></a>
### `bindProjectDebugView`

Rebind a returning note to the still-live captured debugger.

<storycode:copy id="f-75fab5522700-bindProjectDebugView">
/** Rebind a returning note to the still-live captured debugger. */
export function bindProjectDebugView(path: string, view: EditorView) {
  for (const [owner,surface] of locations) if (surface.path === path && view.state.doc.toString() === surface.source) {
    surface.view = view;
    if (surface.frame) revealPreferredDebugLocation(owner,surface.frame);
  }
  emit();
}

</storycode:copy>
<a id="f-75fab5522700-ProjectDebugLinks"></a>
### `ProjectDebugLinks`

Both locations address one paused frame and keep the same live controls.

<storycode:copy id="f-75fab5522700-ProjectDebugLinks">
/** Both locations address one paused frame and keep the same live controls. */
export function ProjectDebugLinks({owner, debug}: {owner:string; debug:DebugSession}) {
  const parent = `project-debug-links:${useId()}`;
  const [error,setError] = useState("");
  const surface = useSurface(owner);
  const frame = debug.frames.find(f => f.id === debug.selectedFrame) ?? debug.frames[0];
  const revision = useUiRevision(() => [owner, version, debug.status, debug.reading?.scope, frame, surface?.source, surface?.view.state.doc.toString(), surface?.view.dom.isConnected]);
  const latestRevision = useRef(revision); latestRevision.current = revision;
  const current = () => !!surface && locations.get(owner) === surface && surface.view.dom.isConnected && surface.view.state.doc.toString() === surface.source && debug.status === "paused" && !!frame;
  const active = !!surface && debug.status === "paused" && !!frame;
  const hasCode = !!frame?.source?.startsWith("hick-project:///") && Number.isInteger(frame.source_line) && (frame.source_line ?? -1) >= 0;
  useUiReading("captured debugger location links", active ? { owner, frame, current: current(), error } : null);
  const invoke = useUiCommands(active ? (["literate", "generated"] as const).map(kind => ({ key: `${parent}:${kind}`, command: {
    label: kind === "literate" ? "Show captured debugger literate source" : "Show captured debugger generated code", parent, subject: parent, parameters: {}, prerequisites: ["Current paused frame and captured project/editor owner"],
    read: () => ({ revision: revision(), enabled: current() && (kind === "literate" || hasCode), reason: "Wait for a paused captured project frame and current source" }),
    execute: async (): Promise<UiOutcome> => {
      if (!current() || !frame) return { status: "unavailable", reason: "The captured debugger frame or editor changed" };
      if (kind === "literate") {
        if (!revealPreferredDebugLocation(owner, frame)) return { status: "unavailable", reason: "The current frame has no exact visible literate source mapping" };
        return { status: "completed", value: { source_selection_requested: true, frame: frame.id } };
      }
      if (!hasCode || !frame.source) return { status: "unavailable", reason: "This frame has no captured project code" };
      const captured = revision();
      await openCapturedCode({ uri: frame.source, range: { start: { line: frame.source_line ?? 0, character: 0 }, end: { line: frame.source_line ?? 0, character: 0 } } }, owner, () => current() && latestRevision.current() === captured);
      return { status: "completed", value: { captured_reading_open_requested: true, frame: frame.id, executed: false } };
    },
  } })) : []);
  if (!active) return null;
  const act = (kind: string) => { void invoke(`${parent}:${kind}`).catch(cause => setError(cause instanceof Error ? cause.message : String(cause))); };
  return <span className="project-debug-links">
    <button className="debug-icon" type="button" aria-label="Show literate source" data-tip="Show literate source" onClick={() => act("literate")}>¶</button>
    <button className="debug-icon" type="button" aria-label="Show generated code" data-tip={!hasCode ? "There is no generated code to show." : "Show generated code"} disabled={!hasCode} onClick={() => act("generated")}>{"{}"}</button>
    {error && <span role="alert">Could not open generated code: {error}</span>}
  </span>;
}

</storycode:copy>
<a id="f-75fab5522700-ProjectDebugSurface"></a>
### `ProjectDebugSurface`

<storycode:copy id="f-75fab5522700-ProjectDebugSurface">
export function ProjectDebugSurface({owner, debug}: {owner:string; debug:DebugSession}) {
  const prompt = usePrompt();
  const surface = useSurface(owner);
  useEffect(() => {
    if (surface && debug.status !== "paused") {
      surface.frame = undefined;
      if (surface.view.dom.isConnected) surface.view.dispatch({effects:setPausedLine.of(null)});
    }
  },[surface,debug.status]);
  if (!surface?.view.dom.isConnected || !["running","paused"].includes(debug.status)) return null;
  return <>
    <DebugStrip {...debug} locationActions={<ProjectDebugLinks owner={owner} debug={debug}/>} capabilities={debug.capabilities ? {...debug.capabilities, goto_targets:false,run_to:false} : null} editorView={surface.view} pausedLine={null}
      onSelectFrame={id => {debug.selectFrame(id); const frame=debug.frames.find(f=>f.id===id); if(frame)revealPreferredDebugLocation(owner,frame);}}
      onStep={debug.step} onStart={() => debug.start()} onStop={debug.stop} onRestart={debug.restart} breakpointMute={debug.breakpointMute} onJumpHere={() => {}}
      onAddWatch={() => { void prompt.askText("Expression to watch:", "", { agent: true }).then(expression => { if(expression) debug.addWatch(expression); }); }} onToggleExceptionFilter={debug.toggleExceptionFilter} onRemoveWatch={debug.removeWatch} />
    <PromptPanel prompt={prompt.prompt} onSettle={prompt.settle}/>
  </>;
}
</storycode:copy>

### Assemble `apps/web/src/debug/projectDebugSurface.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/projectDebugSurface.tsx"><storycode:paste select="#f-75fab5522700-ComparisonSurface"/><storycode:paste select="#f-75fab5522700-comparisons"/><storycode:paste select="#f-75fab5522700-registerCapturedComparison"/><storycode:paste select="#f-75fab5522700-revealComparison"/><storycode:paste select="#f-75fab5522700-Surface"/><storycode:paste select="#f-75fab5522700-locations"/><storycode:paste select="#f-75fab5522700-listeners"/><storycode:paste select="#f-75fab5522700-version"/><storycode:paste select="#f-75fab5522700-subscribe"/><storycode:paste select="#f-75fab5522700-emit"/><storycode:paste select="#f-75fab5522700-useSurface"/><storycode:paste select="#f-75fab5522700-preferCapturedLiterateSurface"/><storycode:paste select="#f-75fab5522700-bindProjectDebugView"/><storycode:paste select="#f-75fab5522700-ProjectDebugLinks"/><storycode:paste select="#f-75fab5522700-ProjectDebugSurface"/></storycode:file>

## Test the behavior: `atomic_scope_never_exposes_a_new_caller_with_the_old_library`

This is the maintained test fragment from `crates/hick-lang/tests/project_debug.rs`; its original guarantee annotation selects this narrative owner. Inspect the assertions below before treating the annotation as coverage.

<a id="f-3d2aa0516f40-atomic_scope_never_exposes_a_new_caller_with_the_old_library"></a>
### `atomic_scope_never_exposes_a_new_caller_with_the_old_library`

<storycode:copy id="f-3d2aa0516f40-atomic_scope_never_exposes_a_new_caller_with_the_old_library">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn atomic_scope_never_exposes_a_new_caller_with_the_old_library() {
    let source = "<hick:project/><hick:file id=\"app\" path=\"app.py\">from library import greet\nprint(greet())\n</hick:file><hick:file id=\"library\" path=\"library.py\">def greet():\n    return 'Hello'\n</hick:file><hick:scope id=\"greeting\" after=\"app library\"><hick:patch id=\"caller\">\n--- a/app.py\n+++ b/app.py\n@@ -1,2 +1,2 @@\n-from library import greet\n-print(greet())\n+from library import welcome\n+print(welcome('Hickory'))\n</hick:patch><hick:patch id=\"complete\" after=\"caller\">\n--- a/library.py\n+++ b/library.py\n@@ -1,2 +1,2 @@\n-def greet():\n-    return 'Hello'\n+def welcome(name):\n+    return 'Hello ' + name\n</hick:patch></hick:scope>";
    let project = evaluate_project(
        "p.md",
        &BTreeMap::from([("p.md".into(), source.replace("><hick:", ">\n<hick:"))]),
        &ProjectTree::default(),
    )
    .unwrap();
    let old = latest_debug_project(
        &project.versions,
        &project.local_states["complete"].0,
        "library.py",
    )
    .unwrap()
    .0;
    assert_eq!(
        project.versions[old].get("app.py").unwrap().bytes.as_ref(),
        b"from library import greet\nprint(greet())\n"
    );
    let old_caller = latest_debug_project(
        &project.versions,
        &project.local_states["caller"].0,
        "app.py",
    )
    .unwrap()
    .0;
    assert_eq!(old, old_caller);
    let new = latest_debug_project(
        &project.versions,
        &project.local_states["caller"].1,
        "app.py",
    )
    .unwrap()
    .0;
    assert_eq!(
        project.versions[new]
            .get("library.py")
            .unwrap()
            .bytes
            .as_ref(),
        b"def welcome(name):\n    return 'Hello ' + name\n"
    );
    assert_eq!(new, project.versions.len() - 1);
}
</storycode:copy>

<a id="output-05e2104e1cc1"></a>
## `crates/hick-debug/src/debug_profiles.rs`

Related contracts: [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-05e2104e1cc1-ProfileSelection"></a>
### `ProfileSelection`

Resolve a profile independently from the source whose breakpoints are primary.

<storycode:copy id="f-05e2104e1cc1-ProfileSelection">
//! Resolve a profile independently from the source whose breakpoints are primary.
use super::*;
use crate::launch_profiles::{self, LaunchInputs, PhysicalSources, Profile};
use hick_lang::ProjectEntry;
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use tokio::io::{AsyncBufReadExt, BufReader};

#[derive(Debug, Clone, Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
pub struct ProfileSelection {
    pub id: String,
    pub fingerprint: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub attach_process: Option<launch_profiles::AttachProcess>,
}
</storycode:copy>
<a id="f-05e2104e1cc1-LaunchContext"></a>
### `LaunchContext`

<storycode:copy id="f-05e2104e1cc1-LaunchContext">
pub struct LaunchContext {
    pub inputs: LaunchInputs,
    pub root: PathBuf,
    pub viewed: String,
    identity: Identity,
}
</storycode:copy>
<a id="f-05e2104e1cc1-Identity"></a>
### `Identity`

<storycode:copy id="f-05e2104e1cc1-Identity">
enum Identity {
    Captured(String),
    Document(PathBuf, Box<hick_lsp::document::HickDocumentState>, String),
    Fence(PathBuf, String),
    Plain(PathBuf),
}
</storycode:copy>
<a id="f-05e2104e1cc1-impl-LaunchContext"></a>
### `impl-LaunchContext`

<storycode:copy id="f-05e2104e1cc1-impl-LaunchContext">
impl LaunchContext {
    pub fn notices(&self) -> &[String] {
        self.inputs.inventory().notices()
    }
    pub fn fingerprint(&self) -> String {
        let mut h = Sha256::new();
        h.update(match &self.inputs {
            LaunchInputs::Workspace(_) => b"physical".as_slice(),
            LaunchInputs::Constructed(_) => b"constructed".as_slice(),
        });
        for (path, entry) in self.inputs.inventory().entries() {
            h.update((path.len() as u64).to_le_bytes());
            h.update(path.as_bytes());
            h.update((entry.bytes.len() as u64).to_le_bytes());
            h.update(&entry.bytes);
            h.update([
                entry.executable as u8,
                matches!(entry.kind, hick_lang::EntryKind::File) as u8,
            ]);
            for origin in &entry.origins {
                h.update(serde_json::to_vec(origin).expect("byte origins are serializable"));
            }
        }
        if let Identity::Document(_, _, raw_source) | Identity::Fence(_, raw_source) = &self.identity {
            h.update(raw_source.as_bytes());
        }
        format!("{:x}", h.finalize())
    }

    pub fn check_expected(&self, code: Option<&str>, document: Option<&str>) -> Result<()> {
        if let Some(code) = code {
            anyhow::ensure!(
                self.inputs
                    .inventory()
                    .get(&self.viewed)
                    .is_some_and(|e| e.bytes.as_ref() == code.as_bytes()),
                "The saved file differs from the displayed code. Save or reload it before choosing a launch profile."
            );
        }
        if let (Some(expected), Identity::Document(_, _, raw_source) | Identity::Fence(_, raw_source)) = (document, &self.identity) {
            anyhow::ensure!(
                raw_source == expected,
                "The document changed. Save or reload it before choosing a launch profile."
            );
        }
        Ok(())
    }
    pub fn profiles(&self) -> Result<Vec<Profile>> {
        if matches!(self.identity, Identity::Fence(_, _)) {
            return Ok(launch_profiles::fence_profiles(&self.viewed));
        }
        launch_profiles::discover(self.inputs.inventory()).map_err(anyhow::Error::msg)
    }
    pub fn process_attach_languages(&self) -> Vec<&'static str> {
        if !matches!(self.identity, Identity::Plain(_) | Identity::Document(..)) {
            return Vec::new();
        }
        hick_plugins::registry().languages(hick_plugins::InterfaceKind::ProcessAttach).collect()
    }

    pub fn selected(&self, selection: &ProfileSelection) -> Result<Profile> {
        anyhow::ensure!(
            self.fingerprint() == selection.fingerprint,
            "The project changed after choosing a launch profile. Open Launch profiles and choose again."
        );
        if let Some(process) = &selection.attach_process {
            anyhow::ensure!(selection.id == launch_profiles::TRANSIENT_ATTACH_ID
                && self.process_attach_languages().contains(&process.language.as_str()),
                "Choose a supported local process in the workspace Debug chooser");
            return Ok(launch_profiles::transient_process_profile(process.clone()));
        }
        if matches!(self.identity, Identity::Fence(_, _)) {
            return self.profiles()?.into_iter().find(|profile| profile.definition.id == selection.id)
                .context("Choose a current Run or Debug profile for this fence.");
        }
        launch_profiles::select(self.inputs.inventory(), Some(&selection.id)).map_err(anyhow::Error::msg)
    }
    pub fn prepare(&self) -> Result<(PathBuf, Option<tempfile::TempDir>)> {
        if matches!(self.identity, Identity::Plain(_)) {
            return Ok((self.root.clone(), None));
        }
        let scratch = tempfile::tempdir()?;
        let tree = self
            .inputs
            .project()
            .context("Launch inputs are not a constructed project")?;
        hick_lsp::write_tree(scratch.path(), tree).map_err(anyhow::Error::msg)?;
        Ok((scratch.path().to_path_buf(), Some(scratch)))
    }
    fn mapping(&self, root: &Path) -> Result<Mapping> {
        match &self.identity {
            Identity::Captured(id) => Mapping::captured(
                self.inputs
                    .project()
                    .context("Captured launch has no constructed project")?,
                root,
                id,
                &self.viewed,
            ),
            Identity::Document(path, state, raw_source) => {
                Mapping::for_contributor(path, &self.root, state, root, raw_source)
            }
            Identity::Fence(path, source) => Mapping::authored_fence(
                path, source, self.inputs.project().context("Missing fence program")?, root, &self.viewed,
            ),
            Identity::Plain(path) => Ok(Mapping::identity(path).with_plain_sources(
                root,
                self.inputs
                    .inventory()
                    .entries()
                    .iter()
                    .filter(|(_, entry)| entry.kind == hick_lang::EntryKind::File)
                    .map(|(path, entry)| (path.as_str(), entry.bytes.as_ref())),
            )),
        }
    }
}
</storycode:copy>
<a id="f-05e2104e1cc1-impl-Registry"></a>
### `impl-Registry`

For Java, retain the selected `.java` file as the launch source. The hosted
adapter resolves the main class and runtime classpath after importing that
project. An explicit binary artifact cannot stand in for that source. The
ordinary source mapping remains the authority for breakpoints and stops.

<storycode:copy id="f-05e2104e1cc1-impl-Registry">
impl Registry {
    pub fn launch_context(
        &self,
        root: &Path,
        uri: &str,
        selection: &str,
        viewed: Option<&str>,
    ) -> Result<LaunchContext> {
        if uri.starts_with("hick-project:///") {
            let (id, path, capture) = self
                .projects
                .get(&tower_lsp::lsp_types::Url::parse(uri)?)
                .map_err(anyhow::Error::msg)?;
            anyhow::ensure!(capture.recorded_fence.is_none(),
                "A recorded message uses its own pinned fence Debug action. Return to the message to launch it.");
            return Ok(LaunchContext {
                inputs: LaunchInputs::Constructed(capture.tree.clone()),
                root: root.into(),
                viewed: path,
                identity: Identity::Captured(id),
            });
        }
        let path = source_document(root, uri)?;
        if is_document(&path) {
            let source = std::fs::read_to_string(&path)?;
            let endpoint =
                hick_lsp::ProjectEndpoint::parse(selection).map_err(anyhow::Error::msg)?;
            if let Some(line) = viewed.and_then(|target| target.strip_prefix("fence:")) {
                anyhow::ensure!(selection == "new" && source.len() <= 1024 * 1024,
                    "Choose a fence in a current saved document of at most 1 MiB.");
                let line: usize = line.parse().context("Choose a code fence's opening line again.")?;
                let start = source.match_indices('\n').nth(line).map(|(at, _)| at + 1)
                    .context("Choose a complete code fence's opening line.")?;
                let region = hick_lang::source_context::source_code_regions(&source)
                    .map_err(anyhow::Error::msg)?.into_iter()
                    .find(|region| region.kind == "fence" && region.from == start)
                    .context("Choose a complete ordinary code fence's opening line.")?;
                let extension = match region.language.as_deref().unwrap_or("").to_ascii_lowercase().as_str() {
                    "py" | "python" | "python3" => "py",
                    "js" | "javascript" | "node" => "js",
                    "ts" | "typescript" => "ts",
                    "rs" | "rust" => "rs",
                    "c" => "c",
                    "cpp" | "c++" | "cxx" => "cpp",
                    "go" | "golang" => "go",
                    "cs" | "csharp" | "c#" => "cs",
                    "rb" | "ruby" => "rb",
                    _ => anyhow::bail!("This fence has no standalone runner. Choose a supported language."),
                };
                let (code, origins) = region.literal_fence(&source, "fence.md", 20_000).map_err(anyhow::Error::msg)?;
                anyhow::ensure!(!code.trim().is_empty(), "Choose a fence containing a program.");
                let program = format!("fence.{extension}");
                let mut entry = ProjectEntry::file(code.into_bytes());
                entry.origins = origins;
                let mut tree = hick_lang::ProjectTree::default();
                tree.insert(&program, entry).map_err(anyhow::Error::msg)?;
                return Ok(LaunchContext {
                    inputs: LaunchInputs::Constructed(tree),
                    root: path.parent().unwrap_or(root).into(),
                    viewed: program,
                    identity: Identity::Fence(path, source),
                });
            }
            let (project_root, state) = crate::debug_documents::debug_launch_state(root, &path, &source, &endpoint)?;
            let mut tree = state.selected_project.clone().unwrap_or_default();
            if state.selected_project.is_none() {
                for file in &state.virtual_files {
                    tree.insert(
                        &file.path,
                        file.project_entry(),
                    )
                    .map_err(anyhow::Error::msg)?;
                }
            }
            let target = if matches!(
                endpoint,
                hick_lsp::ProjectEndpoint::LatestFile { .. }
                    | hick_lsp::ProjectEndpoint::LatestCode { .. }
            ) {
                hick_lsp::debug_selection(
                    state
                        .evaluated_project
                        .as_ref()
                        .context("Missing project")?,
                    &endpoint,
                )
                .map_err(anyhow::Error::msg)?
                .1
            } else {
                viewed
                    .context("Choose a file block before selecting a launch profile")?
                    .into()
            };
            return Ok(LaunchContext {
                inputs: LaunchInputs::Constructed(tree),
                root: project_root,
                viewed: target,
                identity: Identity::Document(path, Box::new(state), source),
            });
        }
        // Workspace discovery respects gitignore, never follows directory symlinks,
        // and reads source/manifests only. It does not materialize a second workspace.
        let mut tree = PhysicalSources::default();
        let lockfiles: std::collections::HashSet<_> = hick_project_env::providers::node::managers()
            .iter().flat_map(|manager| manager.lockfiles.iter().map(String::as_str)).collect();
        for item in ignore::WalkBuilder::new(root)
            .hidden(false)
            .follow_links(false)
            .build()
        {
            let item = match item {
                Ok(item) => item,
                Err(error) => {
                    tree.skip(format!("Some launch inputs could not be observed: {error}"));
                    continue;
                }
            };
            if !item.file_type().is_some_and(|t| t.is_file()) {
                continue;
            }
            let relative_path = item.path().strip_prefix(root)?;
            let Some(relative) = relative_path.to_str() else {
                tree.skip(format!(
                    "Skipped a non-UTF-8 physical source name: {:?}",
                    relative_path
                ));
                continue;
            };
            #[cfg(windows)]
            let relative = relative.replace('\\', "/");
            if let Err(error) = launch_profiles::inventory::validate_workspace_path(&relative) {
                tree.skip(error);
                continue;
            }
            let source_path = std::path::Path::new(&relative);
            let relevant = hick_dap::language_of(source_path).is_some()
                || hick_plugins::routing::script_runner(source_path).is_some()
                || [".py", ".js", ".mjs", ".cjs", ".rs", ".go", ".cs", ".csproj", ".fsproj", ".vbproj", ".run.json"]
                    .iter()
                    .any(|e| relative.ends_with(e))
                || [
                    launch_profiles::CONFIG,
                    "package.json",
                    "Cargo.toml",
                    "go.mod",
                    "pyproject.toml",
                    "pytest.ini",
                    "launchSettings.json",
                ]
                .contains(&item.file_name().to_string_lossy().as_ref());
            if !relevant && item.file_name().to_str().is_some_and(|name| lockfiles.contains(name)) {
                // Launch discovery needs only the lockfile's presence. Include
                // the exact name in the capture without reading lockfile bytes.
                tree.insert(&relative, ProjectEntry::file(Vec::new()))
                    .map_err(anyhow::Error::msg)?;
            } else if relevant {
                if (item.file_name() == "launchSettings.json" || relative.ends_with(".run.json"))
                    && item.metadata().map_or(true, |metadata| metadata.len() > 262_144)
                {
                    tree.skip(format!("Skipped oversized launch settings: {relative}"));
                    // Keep its presence so discovery cannot fall back to a lower-priority file.
                    tree.insert(&relative, ProjectEntry::file(Vec::new()))
                        .map_err(anyhow::Error::msg)?;
                    continue;
                }
                match std::fs::read(item.path()) {
                    Ok(bytes) => {
                        tree.insert(&relative, ProjectEntry::file(bytes))
                            .map_err(anyhow::Error::msg)?;
                    }
                    Err(error) => {
                        tree.skip(format!(
                            "Source {relative:?} was not captured for launch discovery: {error}"
                        ));
                    }
                }
            }
        }
        // Hidden config remains available even if the user's ignore rules hide it.
        let config = root.join(launch_profiles::CONFIG);
        if config.exists() {
            anyhow::ensure!(
                std::fs::symlink_metadata(&config)?.is_file(),
                "{} must be a regular file",
                launch_profiles::CONFIG
            );
            tree.insert(
                launch_profiles::CONFIG,
                ProjectEntry::file(std::fs::read(config)?),
            )
            .map_err(anyhow::Error::msg)?;
        }
        let viewed = path
            .strip_prefix(root.canonicalize()?)?
            .to_str()
            .ok_or_else(|| anyhow::anyhow!("The viewed source name is not UTF-8"))?
            .to_owned();
        #[cfg(windows)]
        let viewed = viewed.replace('\\', "/");
        tree.insert(&viewed, ProjectEntry::file(std::fs::read(&path)?))
            .map_err(anyhow::Error::msg)?;
        Ok(LaunchContext {
            inputs: LaunchInputs::Workspace(tree),
            root: root.into(),
            viewed,
            identity: Identity::Plain(path),
        })
    }

    pub async fn start_profile(
        &self,
        context: LaunchContext,
        selection: &ProfileSelection,
        breakpoints: &[Breakpoint],
        sources: &[hick_dap::SourceBreakpoints],
        function_breakpoints: &[hick_dap::session::FunctionBreakpoint],
        exception_filters: Option<&hick_dap::session::ExceptionSelection>,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        let profile = context.selected(selection)?;
        anyhow::ensure!(
            profile.can_debug,
            "{} is a Run-only profile. Choose Run, or an application profile with a debug adapter.",
            profile.definition.name
        );
        if let Some(attach) = &profile.definition.attach {
            anyhow::ensure!(exception_filters.is_none(), "Exception filters at launch require an owned program");
            anyhow::ensure!(function_breakpoints.is_empty(), "Function breakpoints at launch require an owned program");
            // External sessions own neither a program nor a captured source revision.
            let mapping = Arc::new(context.mapping(&context.root)?);
            let session = match attach {
                launch_profiles::AttachTarget::Endpoint(endpoint) => {
                    on_build(BuildOutput::Note(format!(
                        "Attach {} · loopback port {} · external source revision unverified",
                        profile.definition.name, endpoint.port
                    )));
                    Session::attach_to_endpoint(endpoint.port, endpoint.arguments.clone(), mapping).await?
                }
                launch_profiles::AttachTarget::Process(process) => {
                    let (expected_adapter, pid_argument) = hick_plugins::process_attach(&process.language)
                        .context("The selected language does not support local process attachment")?;
                    if let Some(start_time) = &process.start_time {
                        let discover = hick_plugins::process_discovery(&process.language)
                            .context("This process selection requires a host that supports discovery")?;
                        anyhow::ensure!(discover(Some(process.pid))?.iter().any(|candidate| &candidate.start_time == start_time),
                            "This process exited or changed. Refresh the list and choose again.");
                    }
                    let install_root = self.host_root.as_deref().unwrap_or(&context.root);
                    let adapter = hick_dap::adapter_for_language(&process.language, install_root)?;
                    anyhow::ensure!(adapter.adapter == expected_adapter,
                        "The discovered adapter does not support this process attachment");
                    on_build(BuildOutput::Note(format!(
                        "Attach {} · local PID {} · external source revision unverified",
                        profile.definition.name, process.pid
                    )));
                    Session::attach_to_process(adapter, pid_argument, process.pid, mapping).await?
                }
            };
            return self.register(session, None, Vec::new()).await;
        }
        let (root, mut scratch) = context.prepare()?;
        let build_cwd = safe_cwd(&root, &profile.definition.cwd)?;
        let properties = match &profile.project_debug {
            Some(target) => target.evaluate_properties(&root, &build_cwd, scratch.as_ref().map(|_| context.root.as_path())).await?,
            None => Default::default(),
        };
        let cwd = match profile.project_debug.as_ref().and_then(|target| target.expanded_working_directory(&root, &build_cwd, &properties)) {
            Some(directory) => safe_cwd_path(&root, &directory)?,
            None => build_cwd.clone(),
        };
        run_build(&profile, &build_cwd, on_build).await?;
        let install_root = self.host_root.as_deref().unwrap_or(&context.root);
        let (entry, adapter, program, args, env) = if let Some(target) = &profile.project_debug {
            let adapter = hick_dap::adapter_for_language(target.language, install_root)?;
            let (entry, program) = match &target.input {
                launch_profiles::DebugBuildInput::Manifest(manifest) => {
                    let entry = root.join(manifest);
                    let program = hick_plugins::build::build_selected_project_with_options(
                        target.language, &entry, &root, scratch.as_ref().map(|_| context.root.as_path()),
                        target.build_options(), on_build,
                    ).await?;
                    (entry, program)
                }
                launch_profiles::DebugBuildInput::DotnetFile(source) => {
                    let entry = root.join(source);
                    if scratch.is_none() {
                        scratch = Some(tempfile::tempdir()?);
                    }
                    let owner = scratch.as_ref().context("Missing debug build directory")?;
                    let artifacts = tempfile::Builder::new().prefix("dotnet-debug-").tempdir_in(owner.path())?.keep();
                    let program = hick_dap::build_dotnet_file(&entry, &root, &artifacts, on_build).await?;
                    (entry, program)
                }
            };
            let (mut args, env) = target.process_options(&properties).map_err(anyhow::Error::msg)?;
            let program = if target.managed_executable() {
                let assembly = args.first().context("The executable profile did not specify a managed assembly")?;
                let assembly = cwd.join(assembly).canonicalize().context("The managed assembly in the executable profile does not exist")?;
                anyhow::ensure!(assembly.is_file() && assembly.starts_with(root.canonicalize()?)
                    && assembly.extension().is_some_and(|suffix| suffix.eq_ignore_ascii_case("dll")),
                    "The executable profile must name a managed DLL inside the workspace");
                args.remove(0);
                assembly
            } else {
                program
            };
            (entry, adapter, program, args, env)
        } else {
            let entry = root.join(
                profile
                    .definition
                    .program
                    .as_ref()
                    .context("Profile has no program")?,
            );
            let adapter = hick_dap::adapter_for(&entry, install_root)?;
            let program = if adapter.hosted {
                anyhow::ensure!(profile.definition.artifact.is_none(),
                    "Java Debug resolves the main class from the selected source. Remove the binary artifact from this profile.");
                entry.clone()
            } else if let Some(artifact) = &profile.definition.artifact {
                let artifact = root.join(artifact).canonicalize().context(
                    "The configured debug artifact does not exist. Fix the build or artifact path.",
                )?;
                anyhow::ensure!(
                    artifact.starts_with(root.canonicalize()?),
                    "The debug artifact escapes the project"
                );
                artifact
            } else if scratch.is_some() {
                hick_dap::build(&entry, &root, &context.root, on_build).await?
            } else {
                hick_dap::build_plain(&entry, &root, on_build).await?
            };
            (entry, adapter, program, profile.definition.args.clone(), profile.definition.env.clone())
        };
        let mut extra = profile.definition.debug.as_ref().map_or_else(
            || Ok(serde_json::json!({})), |options| options.launch_arguments(&adapter),
        )?;
        extra["args"] = serde_json::json!(args);
        extra["env"] = serde_json::json!(env);
        if adapter.hosted {
            extra["args"] = serde_json::json!(hick_plugins::java_debug::launch_arguments(&profile.definition.args));
        }
        if hick_dap::language_of(&entry) == Some("python")
            && let Some(python) = hick_project_env::python_interpreter(&context.root, &context.root)
        {
            extra["python"] = serde_json::json!(python);
        }
        on_build(BuildOutput::Note(format!(
            "Debug {} · source {} · project {}",
            profile.definition.name,
            context.viewed,
            context.fingerprint()
        )));
        let mapping = context.mapping(&root)?;
        self.start_discovered_session(
            Launch {
                function_breakpoints: function_breakpoints.to_vec(),
                exception_filters: exception_filters.cloned(),
                transport: adapter.transport,
                multi_session: adapter.multi_session,
                adapter_extra: adapter.launch_extra.clone(),
                adapter: adapter.command,
                program,
                cwd,
                extra,
            },
            adapter.hosted.then_some((root.clone(), install_root)),
            mapping,
            breakpoints,
            sources,
            on_build,
            scratch,
            profile.browser_on_listen,
        )
        .await
    }
}
</storycode:copy>
<a id="debug-source-document-identity"></a>
### Decode a source identity once, then confine its physical path

A URI path is not a filesystem spelling. Decode percent escapes exactly once so
literal percent signs, question marks and Unicode keep their identity. Refuse
malformed escapes, query/fragment ambiguity, traversal and symlink escapes before
using the same resolver for profile discovery, launch and live breakpoints.
Captured-project URIs remain owned by the immutable session mapping.

<storycode:copy id="debug-source-document-identity">
pub fn source_document(root: &Path, source: &str) -> Result<PathBuf> {
    if source.starts_with("hick-project:///") {
        return Ok(PathBuf::from(source));
    }
    let relative = if let Some(encoded) = source.strip_prefix("hick:///") {
        anyhow::ensure!(
            !encoded.contains(['?', '#']),
            "Encode literal query/fragment characters in the source URI, then request Debug again."
        );
        let input = encoded.as_bytes();
        let mut bytes = Vec::with_capacity(input.len());
        let mut at = 0;
        while at < input.len() {
            if input[at] == b'%' {
                let digits = input.get(at + 1..at + 3).context(
                    "Malformed source URI escape. Encode its literal percent signs and try again.",
                )?;
                let hex = |b: u8| (b as char).to_digit(16).map(|n| n as u8);
                let byte = hex(digits[0]).zip(hex(digits[1])).map(|(a,b)|a*16+b).context("Malformed source URI escape. Encode its literal percent signs and try again.")?;
                bytes.push(byte);
                at += 3;
            } else {
                bytes.push(input[at]);
                at += 1;
            }
        }
        String::from_utf8(bytes)
            .context("Source URI is not valid UTF-8. Choose a workspace source again.")?
    } else {
        source.to_owned()
    };
    launch_profiles::inventory::validate_workspace_path(&relative).map_err(anyhow::Error::msg)?;
    let path = root.join(&relative).canonicalize().with_context(|| {
        format!("Cannot resolve source {relative}. Save or reopen it before Debug.")
    })?;
    anyhow::ensure!(
        path.to_str().is_some(),
        "The adapter cannot represent this exact source path as UTF-8. Choose a supported source path."
    );
    anyhow::ensure!(
        path.starts_with(root.canonicalize()?),
        "Debug source is outside the open folder. Choose a workspace source."
    );
    anyhow::ensure!(
        std::fs::symlink_metadata(&path)?.is_file(),
        "Debug source must be a regular file. Choose a source file."
    );
    Ok(path)
}
</storycode:copy>

<a id="f-05e2104e1cc1-safe_cwd"></a>
### `safe_cwd`

<storycode:copy id="f-05e2104e1cc1-safe_cwd">
pub fn safe_cwd(root: &Path, relative: &str) -> Result<PathBuf> {
    safe_cwd_path(root, &root.join(relative))
}
fn safe_cwd_path(root: &Path, directory: &Path) -> Result<PathBuf> {
    let path = directory.canonicalize().context(
        "The launch working directory does not exist in the active workspace. Fix the launch profile."
    )?;
    anyhow::ensure!(
        path.starts_with(root.canonicalize()?),
        "Launch working directory escapes this project. Fix the launch profile."
    );
    Ok(path)
}
</storycode:copy>
<a id="f-05e2104e1cc1-run_build"></a>
### `run_build`

<storycode:copy id="f-05e2104e1cc1-run_build">
async fn run_build(
    profile: &Profile,
    cwd: &Path,
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<()> {
    let argv = &profile.definition.build;
    if argv.is_empty() {
        return Ok(());
    }
    on_build(BuildOutput::Cmd(format!("{argv:?}")));
    let mut child = tokio::process::Command::new(&argv[0])
        .args(&argv[1..])
        .current_dir(cwd)
        .envs(&profile.definition.env)
        .stdout(std::process::Stdio::piped())
        .stderr(std::process::Stdio::piped())
        .kill_on_drop(true)
        .spawn()?;
    let mut out = BufReader::new(child.stdout.take().context("Missing build stdout")?).lines();
    let mut err = BufReader::new(child.stderr.take().context("Missing build stderr")?).lines();
    let (mut stdout, mut stderr) = (true, true);
    while stdout || stderr {
        tokio::select! {
            line = out.next_line(), if stdout => match line? {Some(line)=>on_build(BuildOutput::Out(line)),None=>stdout=false},
            line = err.next_line(), if stderr => match line? {Some(line)=>on_build(BuildOutput::Err(line)),None=>stderr=false},
        }
    }
    let status = child.wait().await?;
    on_build(BuildOutput::Exit(status.code().unwrap_or(-1)));
    anyhow::ensure!(
        status.success(),
        "Build for {} failed; see its output and fix the profile or project.",
        profile.definition.name
    );
    Ok(())
}
</storycode:copy>

### Assemble `crates/hick-debug/src/debug_profiles.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-debug/src/debug_profiles.rs"><storycode:paste select="#f-05e2104e1cc1-ProfileSelection"/><storycode:paste select="#f-05e2104e1cc1-LaunchContext"/><storycode:paste select="#f-05e2104e1cc1-Identity"/><storycode:paste select="#f-05e2104e1cc1-impl-LaunchContext"/><storycode:paste select="#f-05e2104e1cc1-impl-Registry"/><storycode:paste select="#debug-source-document-identity"/><storycode:paste select="#f-05e2104e1cc1-safe_cwd"/><storycode:paste select="#f-05e2104e1cc1-run_build"/></storycode:file>

<a id="output-01e001976095"></a>
## `crates/hick-debug/src/launch_profiles.rs`

Related contracts: [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-01e001976095-CONFIG"></a>
### `CONFIG`

Launch discovery is read-only. Providers and manual profiles produce one model.

<storycode:copy id="f-01e001976095-CONFIG">
//! Launch discovery is read-only. Providers and manual profiles produce one model.
use hick_lang::EntryKind;
#[path = "launch_inventory.rs"]
pub mod inventory;
pub use inventory::{LaunchInputs, PhysicalSources, SourceInventory};
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, BTreeSet};

pub const CONFIG: &str = ".hick-launch.json";
</storycode:copy>
<a id="f-01e001976095-Definition"></a>
### `Definition`

A saved `.hick-launch.json` program profile can choose debugger behavior with
`"debug": {"just_my_code": false, "stop_at_entry": true}`. The adapter mapping
declares supported keys in its language module. Omitted values keep the debugger defaults. The Run
command and process attachment keep their existing behavior. Entry-stop tests
check a .NET call into another assembly and verify that JavaScript and Python
stop before writing a file on their first source line. Go checks the process
entry before its first write. The Python stepping test compares both settings
of Just My Code on a call into the standard library.

An attach profile names either a running loopback DAP endpoint or a local
process already selected by the user. On hosts with a discovery provider, an
explicit refresh lists candidates and records the process start identity so a
stale selection can be refused. A hand-entered PID does not have this evidence.
A local process target supplies a nonzero PID and a language with a registered
adapter protocol. For example, an entry in `.hick-launch.json` can use
`"attach": {"pid": 12345, "language": "csharp"}`. Both forms use the Debug
profile chooser and detach on disconnect. A one-off process selected in the
chooser uses the same workspace fingerprint and stays out of saved profiles
and remembered launch choices. Frame locations remain unverified
against editor bytes, so source-bound breakpoint actions stay unavailable.

<storycode:copy id="f-01e001976095-Definition">
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(untagged)]
pub enum AttachTarget {
    Endpoint(AttachEndpoint),
    Process(AttachProcess),
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct AttachEndpoint {
    pub port: u16,
    #[serde(default = "attach_arguments")]
    pub arguments: serde_json::Value,
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct AttachProcess {
    pub pid: std::num::NonZeroU32,
    pub language: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub start_time: Option<String>,
}

pub const TRANSIENT_ATTACH_ID: &str = "transient-process-attach";

pub fn transient_process_profile(target: AttachProcess) -> Profile {
    let mut selected = profile(
        TRANSIENT_ATTACH_ID.into(), format!("Attach to PID {}", target.pid),
        None, Vec::new(), ".".into(), "Local process chooser",
    );
    selected.can_debug = true;
    selected.definition.attach = Some(AttachTarget::Process(target));
    selected
}

fn attach_arguments() -> serde_json::Value { serde_json::json!({}) }

#[derive(Clone, Debug, Default, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct DebugOptions {
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub just_my_code: Option<bool>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub stop_at_entry: Option<bool>,
}

impl DebugOptions {
    pub(crate) fn launch_arguments(&self, adapter: &hick_dap::Discovered) -> anyhow::Result<serde_json::Value> {
        let mut args = serde_json::json!({});
        for (value, key, label) in [
            (self.just_my_code, adapter.launch_keys.just_my_code, "Just My Code"),
            (self.stop_at_entry, adapter.launch_keys.stop_at_entry, "Stop at Entry"),
        ] {
            if let Some(enabled) = value {
                let key = key.ok_or_else(|| anyhow::anyhow!(
                    "The {} adapter does not expose a {label} launch option", adapter.adapter,
                ))?;
                args[key] = serde_json::json!(enabled);
            }
        }
        Ok(args)
    }
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Definition {
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub attach: Option<AttachTarget>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub debug: Option<DebugOptions>,
    pub id: String,
    pub name: String,
    #[serde(default)]
    pub program: Option<String>,
    #[serde(default)]
    pub command: Vec<String>,
    #[serde(default)]
    pub artifact: Option<String>,
    #[serde(default)]
    pub args: Vec<String>,
    #[serde(default)]
    pub env: BTreeMap<String, String>,
    #[serde(default = "root")]
    pub cwd: String,
    #[serde(default)]
    pub build: Vec<String>,
    #[serde(default)]
    pub default: bool,
}
</storycode:copy>
<a id="f-01e001976095-root"></a>
### `root`

<storycode:copy id="f-01e001976095-root">
fn root() -> String {
    ".".into()
}
</storycode:copy>
<a id="f-01e001976095-Profile"></a>
### `Profile`

<storycode:copy id="f-01e001976095-Profile">
#[derive(Clone, Debug, Serialize)]
pub struct Profile {
    #[serde(flatten)]
    pub definition: Definition,
    pub origin: String,
    pub can_debug: bool,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub declaration: Option<ProfileDeclaration>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub browser_on_listen: Option<String>,
    #[serde(skip)]
    pub(crate) project_debug: Option<ProjectDebug>,
}

/// A declaration in a saved JSON manifest, independent of its launch backend.
#[derive(Clone, Debug, Serialize)]
pub struct ProfileDeclaration {
    pub path: String,
    pub section: &'static str,
    pub key: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub identity_field: Option<&'static str>,
    pub label: String,
}

#[derive(Clone, Debug)]
pub(crate) struct ProjectDebug {
    pub language: &'static str,
    pub input: DebugBuildInput,
    cwd: Option<String>,
    pub framework: Option<String>,
    pub configuration: Option<String>,
    platform: Option<String>,
    executable_settings_dir: Option<String>,
    launch_name: String,
    command_line: String,
    application_url: Option<String>,
    env: BTreeMap<String, String>,
}

#[derive(Clone, Debug)]
pub(crate) enum DebugBuildInput {
    Manifest(String),
    DotnetFile(String),
}

</storycode:copy>
<a id="f-01e001976095-Config"></a>
### `Config`

<storycode:copy id="f-01e001976095-Config">
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Config {
    version: u32,
    profiles: Vec<Definition>,
}
</storycode:copy>
<a id="f-01e001976095-Provider"></a>
### `Provider`

Each provider receives the same immutable project, without starting tools.

<storycode:copy id="f-01e001976095-Provider">
/// Each provider receives the same immutable project, without starting tools.
pub trait Provider {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String>;
}
</storycode:copy>
<a id="f-01e001976095-Applications"></a>
### `Applications`

<storycode:copy id="f-01e001976095-Applications">
pub struct Applications;
</storycode:copy>
<a id="f-01e001976095-PackageScripts"></a>
### `PackageScripts`

<storycode:copy id="f-01e001976095-PackageScripts">
pub struct PackageScripts;
</storycode:copy>
<a id="f-01e001976095-PythonTests"></a>
### `PythonTests`

<storycode:copy id="f-01e001976095-PythonTests">
pub struct PythonTests;
</storycode:copy>
<a id="f-01e001976095-profile"></a>
### `profile`

<storycode:copy id="f-01e001976095-profile">
fn profile(
    id: String,
    name: String,
    program: Option<String>,
    command: Vec<String>,
    cwd: String,
    origin: &str,
) -> Profile {
    let can_debug = program
        .as_ref()
        .is_some_and(|p| hick_dap::language_of(std::path::Path::new(p)).is_some());
    Profile {
        definition: Definition {
            attach: None,
            debug: None,
            id,
            name,
            program,
            command,
            artifact: None,
            cwd,
            args: vec![],
            env: BTreeMap::new(),
            build: vec![],
            default: false,
        },
        origin: origin.into(),
        can_debug,
        declaration: None,
        browser_on_listen: None,
        project_debug: None,
    }
}
</storycode:copy>
<a id="f-01e001976095-command_profile"></a>
### `command_profile`

Existing test gutters and command providers share the same launch model.

<storycode:copy id="f-01e001976095-command_profile">
/// Existing test gutters and command providers share the same launch model.
pub fn command_profile(
    id: String,
    name: String,
    command: Vec<String>,
    cwd: String,
    origin: &str,
) -> Profile {
    profile(id, name, None, command, cwd, origin)
}
</storycode:copy>
<a id="f-01e001976095-text"></a>
### `text`

<storycode:copy id="f-01e001976095-text">
pub(crate) fn fence_profiles(program: &str) -> Vec<Profile> {
    let binary = &format!("./fence-program{}", std::env::consts::EXE_SUFFIX);
    let (command, compiler): (Vec<&str>, Option<&str>) = match program {
        "fence.py" => (vec!["python3", program], None),
        "fence.js" | "fence.ts" => (vec!["node", program], None),
        "fence.rb" => (vec!["ruby", program], None),
        "fence.go" => (vec!["go", "run", program], None),
        "fence.cs" => (vec!["dotnet", "run", "--file", program], None),
        "fence.rs" => (vec![binary], Some("rustc")),
        "fence.c" => (vec![binary], Some("cc")),
        "fence.cpp" => (vec![binary], Some("c++")),
        _ => return Vec::new(),
    };
    let mut run = command_profile("fence-run".into(), "fence".into(),
        command.into_iter().map(str::to_owned).collect(), ".".into(), "fence");
    if let Some(compiler) = compiler {
        run.definition.build = [compiler, program, "-o", binary].into_iter().map(str::to_owned).collect();
    }
    let debug = profile("fence-debug".into(), program.into(), Some(program.into()), vec![], ".".into(), "fence");
    if debug.can_debug { vec![run, debug] } else { vec![run] }
}

fn text<'a>(tree: &'a dyn SourceInventory, path: &str) -> Option<&'a str> {
    let entry = tree.get(path)?;
    (entry.kind == EntryKind::File)
        .then(|| std::str::from_utf8(&entry.bytes).ok())
        .flatten()
}
</storycode:copy>
<a id="f-01e001976095-impl-Provider-for-Applications"></a>
### `impl-Provider for Applications`

Conservative syntax-shaped discovery, not a claim about call-graph reachability.

Offer a Java application when a saved file has a conventional static `main`
shape. Allow whitespace between tokens, including a line break. Launch
still requires the hosted debugger to resolve a main class in that exact
source, so discovery does not authorize a different project candidate.

<storycode:copy id="f-01e001976095-impl-Provider-for-Applications">
/// Conservative syntax-shaped discovery, not a claim about call-graph reachability.
impl Provider for Applications {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        let mut found = vec![];
        for path in tree.entries().keys() {
            let Some(source) = text(tree, path) else {
                continue;
            };
            let is_test = path
                .rsplit('/')
                .next()
                .is_some_and(|p| p.starts_with("test_") || p.ends_with("_test.py"));
            let is_script = hick_plugins::routing::script_runner(std::path::Path::new(path)).is_some();
            let runnable = if is_script {
                true
            } else if path.ends_with(".py") && !is_test {
                source.lines().any(|line| {
                    if line.starts_with(char::is_whitespace) {
                        return false;
                    }
                    let line = line.trim();
                    line.starts_with("if __name__")
                        || line.starts_with("print(")
                        || line.starts_with("asyncio.run(")
                })
            } else if path.ends_with(".js") || path.ends_with(".mjs") || path.ends_with(".cjs") {
                source.contains("console.")
                    || source.contains(".listen(")
                    || path.ends_with("/index.js")
                    || path == "index.js"
            } else if path.ends_with(".rs") {
                (path.ends_with("main.rs") || path.contains("/src/bin/"))
                    && source.contains("fn main(")
            } else if path.ends_with(".go") {
                source.contains("func main(")
            } else if path.ends_with(".java") {
                static MAIN: std::sync::LazyLock<regex::Regex> = std::sync::LazyLock::new(|| {
                    regex::Regex::new(r"\bstatic\s+void\s+main\s*\(").expect("valid Java main pattern")
                });
                MAIN.is_match(source)
            } else if path.ends_with(".cs") {
                path.ends_with("Program.cs")
                    || source.contains("static void Main(")
                    || source.contains("static async Task Main(")
            } else if path.ends_with(".fs") {
                path.ends_with("/Program.fs") || path == "Program.fs" || source.contains("[<EntryPoint>]")
            } else if path.ends_with(".vb") {
                path.ends_with("/Program.vb") || path == "Program.vb" || source.to_ascii_lowercase().contains("sub main(")
            } else {
                false
            };
            if runnable {
                let manifest = if path.ends_with(".rs") {
                    Some("Cargo.toml")
                } else if path.ends_with(".cs") {
                    Some(".csproj")
                } else if path.ends_with(".fs") {
                    Some(".fsproj")
                } else if path.ends_with(".vb") {
                    Some(".vbproj")
                } else {
                    None
                };
                let cwd = if is_script {
                    path.rsplit_once('/').map_or(".", |(folder, _)| folder)
                } else {
                    manifest
                        .and_then(|name| {
                            tree.entries()
                                .keys()
                                .filter(|p| p.ends_with(name))
                                .filter_map(|p| {
                                    let dir = p.rsplit_once('/').map_or("", |(d, _)| d);
                                    (dir.is_empty() || path.starts_with(&format!("{dir}/")))
                                        .then_some(dir)
                                })
                                .max_by_key(|p| p.len())
                        })
                        .filter(|p| !p.is_empty())
                        .unwrap_or(".")
                };
                found.push(profile(
                    format!("app:{path}"),
                    path.clone(),
                    Some(path.clone()),
                    vec![],
                    cwd.into(),
                    "application",
                ));
            }
        }
        Ok(found)
    }
}
</storycode:copy>
<a id="dotnet-launch-settings"></a>
### .NET launch settings

A launch settings file belongs to the single SDK project in its parent project directory. Run passes the original profile name to the SDK for Project and Executable profiles. An Executable profile that invokes dotnet with a managed DLL also offers Debug, using the explicit workspace assembly and the profile arguments after its path. Debug uses a provider-owned project target with separately decoded process arguments and environment. The target joins the existing adapter and source-mapping path, and carries the exact selected manifest through the build. A literal unconditional framework list contributes separately labeled Run and Debug choices. The selected framework is passed to the SDK and checked against the assembly query. Percent-delimited variables in arguments, environment values, and the debug working directory expand at launch from the host environment. Simple MSBuild properties are evaluated for the selected project and framework at Debug time. The picker receives no evaluated values. The admitted debug session carries its profile’s browser route to its own terminal. The optional debuggee working directory is resolved from the project folder, including the `$(ProjectDir)` prefix, and checked against the active workspace tree before compilation. A settings file shared by multiple candidate projects is ambiguous. A matching `App.run.json` identifies a standalone `App.cs` for the file-based runner. If the directory also has traditional settings, the SDK gives those priority.

An SDK project that declares a static executable output also contributes an
SDK defaults choice. Run uses the selected manifest and skips launch settings.
Debug builds the same manifest and framework with the managed adapter, without
applying a named profile's environment. Discovery reads authored project bytes
and does not evaluate MSBuild. An authored `Configurations` list adds a
choice for each literal name on both SDK defaults and named profiles. Run,
Debug compilation, assembly resolution and launch-property lookup all use
the same explicit configuration. An authored `Platforms` list adds platform
choices to these profiles. The selected MSBuild platform is used to launch,
compile and locate the resulting assembly, and to resolve profile properties.
The focused fixture covers exact project names,
multi-target selection, the Web SDK default, and library exclusion.

<storycode:copy id="dotnet-launch-settings">
struct DotnetProfiles;

/// Preserve strings while removing the two JSON extensions accepted by
/// SDK launch settings: comments and a comma before a closing delimiter.
fn launch_settings_json(source: &str) -> Option<serde_json::Value> {
    let mut clean = Vec::with_capacity(source.len());
    let mut input = source.trim_start_matches('\u{feff}').bytes().peekable();
    let mut quoted = false;
    let mut comma = None;
    while let Some(byte) = input.next() {
        if quoted {
            clean.push(byte);
            match byte {
                b'"' => quoted = false,
                b'\\' => clean.push(input.next()?),
                _ => {}
            }
            continue;
        }
        if byte == b'/' && input.peek() == Some(&b'/') {
            for part in input.by_ref() {
                if part == b'\n' { clean.push(part); break; }
            }
            continue;
        }
        if byte == b'/' && input.peek() == Some(&b'*') {
            input.next();
            clean.push(b' ');
            loop {
                if input.next()? == b'*' && input.peek() == Some(&b'/') {
                    input.next();
                    break;
                }
            }
            continue;
        }
        if !byte.is_ascii_whitespace() {
            if matches!(byte, b']' | b'}') && let Some(at) = comma {
                clean[at] = b' ';
            }
            comma = (byte == b',').then_some(clean.len());
        }
        quoted = byte == b'"';
        clean.push(byte);
    }
    serde_json::from_slice(&clean).ok()
}

/// Decode the double quotes and backslashes used by .NET process arguments.
/// The profile supplies an argument string, not a shell program.
fn dotnet_arguments(input: &str) -> Option<Vec<String>> {
    if input.contains('\0') { return None; }
    let mut input = input.chars().peekable();
    let mut args = Vec::new();
    while input.peek().is_some() {
        while input.next_if(|c| matches!(c, ' ' | '\t')).is_some() {}
        if input.peek().is_none() { break; }
        let mut arg = String::new();
        let mut quoted = false;
        while let Some(&next) = input.peek() {
            if !quoted && matches!(next, ' ' | '\t') { break; }
            let mut slashes = 0;
            while input.next_if_eq(&'\\').is_some() { slashes += 1; }
            if input.next_if_eq(&'"').is_some() {
                arg.extend(std::iter::repeat_n('\\', slashes / 2));
                if slashes % 2 != 0 || quoted && input.next_if_eq(&'"').is_some() {
                    arg.push('"');
                } else {
                    quoted = !quoted;
                }
            } else {
                arg.extend(std::iter::repeat_n('\\', slashes));
                if let Some(c) = input.next_if(|c| quoted || !matches!(c, ' ' | '\t')) {
                    arg.push(c);
                }
            }
        }
        args.push(arg);
    }
    Some(args)
}

fn dotnet_project_debug(language: &'static str, input: DebugBuildInput, launch: &str, settings: &serde_json::Value) -> Option<ProjectDebug> {
    let valid_template = |value: &str| !value.contains('\0') && dotnet_property_names(value).is_some();
    let cwd = match settings.get("workingDirectory") {
        None | Some(serde_json::Value::Null) => None,
        Some(value) => {
            let path = value.as_str()?;
            if !valid_template(path) { return None; }
            (!path.is_empty()).then(|| match path.strip_prefix("$(ProjectDir)") {
                Some(suffix) => format!("$(ProjectDir){}", suffix.trim_start_matches(['/', '\\'])),
                None => path.to_owned(),
            })
        }
    };
    let command_line = match settings.get("commandLineArgs") {
        None => String::new(),
        Some(value) => value.as_str().filter(|value| valid_template(value))?.into(),
    };
    let application_url = match settings.get("applicationUrl") {
        None => None,
        Some(url) => Some(url.as_str().filter(|value| valid_template(value))?.into()),
    };
    let mut env = BTreeMap::new();
    if let Some(variables) = settings.get("environmentVariables") {
        for (key, value) in variables.as_object()? {
            if key.is_empty() || key.contains(['=', '\0']) { return None; }
            env.insert(key.clone(), value.as_str().filter(|value| valid_template(value))?.into());
        }
    }
    Some(ProjectDebug {
        language, input, cwd, framework: None, configuration: None, platform: None, executable_settings_dir: None, launch_name: launch.into(),
        command_line, application_url, env,
    })
}

/// Expand percent references once, using the debug host environment. A missing
/// variable remains readable as an unchanged reference.
fn expand_dotnet_environment(mut template: &str, read: &impl Fn(&str) -> Option<String>) -> String {
    let mut result = String::new();
    while let Some((prefix, reference)) = template.split_once('%') {
        result.push_str(prefix);
        if let Some((key, suffix)) = reference.split_once('%')
            && !key.is_empty()
            && let Some(value) = read(key)
        {
            result.push_str(&value);
            template = suffix;
        } else {
            result.push('%');
            template = reference;
        }
    }
    result.push_str(template);
    result
}

/// Accept simple property names. Property functions and item expressions
/// have different execution semantics and are not passed to the CLI as switches.
fn dotnet_property_names(mut template: &str) -> Option<Vec<&str>> {
    let mut names = Vec::new();
    while let Some((_, reference)) = template.split_once("$(") {
        let (name, tail) = reference.split_once(')')?;
        if !name.starts_with(|c: char| c.is_ascii_alphabetic() || c == '_')
            || !name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_')
        {
            return None;
        }
        names.push(name);
        template = tail;
    }
    Some(names)
}

fn expand_dotnet_properties(mut template: &str, properties: &BTreeMap<String, String>) -> String {
    let mut result = String::new();
    while let Some((prefix, reference)) = template.split_once("$(") {
        let Some((name, tail)) = reference.split_once(')') else { break; };
        result.push_str(prefix);
        if let Some(value) = properties.get(&name.to_ascii_lowercase()) {
            result.push_str(value);
        }
        template = tail;
    }
    result.push_str(template);
    result
}

impl ProjectDebug {
    pub fn build_options(&self) -> hick_plugins::build::DotnetBuildOptions<'_> {
        hick_plugins::build::DotnetBuildOptions {
            framework: self.framework.as_deref(),
            configuration: self.configuration.as_deref(),
            platform: self.platform.as_deref(),
        }
    }

    pub async fn evaluate_properties(
        &self,
        root: &std::path::Path,
        project_folder: &std::path::Path,
        cache_root: Option<&std::path::Path>,
    ) -> anyhow::Result<BTreeMap<String, String>> {
        let templates = self.cwd.iter().chain([&self.command_line]).chain(self.application_url.iter()).chain(self.env.values());
        let mut names = BTreeMap::new();
        for template in templates {
            for name in dotnet_property_names(template).expect("profile templates were validated") {
                if !name.eq_ignore_ascii_case("ProjectDir") {
                    names.entry(name.to_ascii_lowercase()).or_insert(name);
                }
            }
        }
        let mut properties = BTreeMap::from([("projectdir".into(), format!("{}{sep}", project_folder.display(),
            sep = std::path::MAIN_SEPARATOR))]);
        if !names.is_empty() {
            let (path, standalone) = match &self.input {
                DebugBuildInput::Manifest(path) => (path, false),
                DebugBuildInput::DotnetFile(path) => (path, true),
            };
            properties.extend(hick_plugins::build::query_dotnet_launch_properties_with_options(
                &root.join(path), root, cache_root, standalone, self.build_options(),
                &names.into_values().collect::<Vec<_>>(),
            ).await?);
        }
        Ok(properties)
    }

    pub fn expanded_working_directory(&self, root: &std::path::Path, project_folder: &std::path::Path, properties: &BTreeMap<String, String>) -> Option<std::path::PathBuf> {
        let value = self.cwd.as_deref()?;
        let expanded = expand_dotnet_properties(value, properties);
        let path = expand_dotnet_environment(&expanded, &|key| std::env::var(key).ok());
        let base = self.executable_settings_dir.as_deref()
            .map_or_else(|| project_folder.to_path_buf(), |directory| root.join(directory));
        Some(base.join(path))
    }

    pub fn managed_executable(&self) -> bool {
        self.executable_settings_dir.is_some()
    }

    pub fn process_options(&self, properties: &BTreeMap<String, String>) -> Result<(Vec<String>, BTreeMap<String, String>), String> {
        self.process_options_with(properties, &|key| std::env::var(key).ok())
    }

    fn process_options_with(&self, properties: &BTreeMap<String, String>, read: &impl Fn(&str) -> Option<String>) -> Result<(Vec<String>, BTreeMap<String, String>), String> {
        let expand = |value: &str| expand_dotnet_environment(&expand_dotnet_properties(value, properties), read);
        let mut env = BTreeMap::new();
        if !self.launch_name.is_empty() {
            env.insert("DOTNET_LAUNCH_PROFILE".into(), self.launch_name.clone());
        }
        if let Some(url) = &self.application_url {
            let url = expand_dotnet_properties(url, properties);
            if !url.is_empty() {
                env.insert("ASPNETCORE_URLS".into(), url);
            }
        }
        env.extend(self.env.iter().map(|(key, value)| (key.clone(), expand(value))));
        // The SDK expands the raw argument string before splitting it into argv.
        let args = dotnet_arguments(&expand(&self.command_line))
            .ok_or("The expanded launch arguments contain an invalid character.")?;
        Ok((args, env))
    }
}

fn add_dotnet_configuration_choices(found: &mut Vec<Profile>, profile: Profile, configurations: &[String]) {
    for configuration in configurations {
        let mut variant = profile.clone();
        variant.definition.id = format!("dotnet-config:{}:{configuration}", variant.definition.id);
        variant.definition.name = format!("{} · {configuration}", variant.definition.name);
        variant.definition.command.extend(["--configuration".into(), configuration.clone()]);
        if let Some(debug) = &mut variant.project_debug {
            debug.configuration = Some(configuration.clone());
        }
        if let Some(declaration) = &mut variant.declaration {
            declaration.label = format!("{} · {configuration}", declaration.label);
        }
        found.push(variant);
    }
    found.push(profile);
}

fn add_dotnet_platform_choices(found: &mut Vec<Profile>, profile: Profile, configurations: &[String], platforms: &[String]) {
    for platform in platforms {
        let mut variant = profile.clone();
        variant.definition.id = format!("dotnet-platform:{}:{platform}", variant.definition.id);
        variant.definition.name = format!("{} · {platform}", variant.definition.name);
        variant.definition.command.push(format!("--property:Platform={platform}"));
        if let Some(debug) = &mut variant.project_debug {
            debug.platform = Some(platform.clone());
        }
        if let Some(declaration) = &mut variant.declaration {
            declaration.label = format!("{} · {platform}", declaration.label);
        }
        add_dotnet_configuration_choices(found, variant, configurations);
    }
    add_dotnet_configuration_choices(found, profile, configurations);
}

fn add_dotnet_project_choices(
    found: &mut Vec<Profile>,
    profile: Profile,
    id: &str,
    frameworks: &[String],
    configurations: &[String],
    platforms: &[String],
) {
    if frameworks.is_empty() {
        add_dotnet_platform_choices(found, profile, configurations, platforms);
        return;
    }
    for framework in frameworks {
        let mut variant = profile.clone();
        variant.definition.id = format!("{id}:{framework}");
        variant.definition.name = format!("{} · {framework}", variant.definition.name);
        variant.definition.command.extend(["--framework".into(), framework.clone()]);
        if let Some(debug) = &mut variant.project_debug {
            debug.framework = Some(framework.clone());
        }
        if let Some(declaration) = &mut variant.declaration {
            declaration.label = format!("{} · {framework}", declaration.label);
        }
        add_dotnet_platform_choices(found, variant, configurations, platforms);
    }
}

impl Provider for DotnetProfiles {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        let mut found = Vec::new();
        for path in tree.entries().keys() {
            let (folder, name) = path.rsplit_once('/').unwrap_or(("", path));
            let Some(project_source) = text(tree, path) else { continue; };
            let relative = |file: &str| if folder.is_empty() { file.into() } else { format!("{folder}/{file}") };
            let project_language = match name.rsplit_once('.').map(|(_, suffix)| suffix) {
                Some("csproj") => Some("csharp"),
                Some("fsproj") => Some("fsharp"),
                Some("vbproj") => Some("vb"),
                _ => None,
            };
            let frameworks = project_language.map_or_else(Vec::new, |_| {
                hick_plugins::declared_dotnet_launch_frameworks(project_source)
            });
            let configurations = project_language.map_or_else(Vec::new, |_| {
                hick_plugins::declared_dotnet_launch_configurations(project_source)
            });
            let platforms = project_language.map_or_else(Vec::new, |_| {
                hick_plugins::declared_dotnet_launch_platforms(project_source)
            });
            if let Some(language) = project_language
                && hick_plugins::declares_dotnet_executable(project_source)
            {
                let id = format!("dotnet-default:{path}");
                let mut profile = command_profile(
                    id.clone(), format!("{path} · SDK defaults"),
                    vec!["dotnet".into(), "run".into(), "--project".into(), format!("./{name}"),
                        "--no-launch-profile".into()],
                    if folder.is_empty() { ".".into() } else { folder.into() },
                    path,
                );
                profile.project_debug = dotnet_project_debug(language, DebugBuildInput::Manifest(path.clone()), "", &serde_json::Value::Null);
                profile.can_debug = profile.project_debug.is_some();
                add_dotnet_project_choices(&mut found, profile, &id, &frameworks, &configurations, &platforms);
            }
            let (flag, settings) = match name.rsplit_once('.') {
                Some((stem, "cs")) => {
                    let flat = relative(&format!("{stem}.run.json"));
                    if tree.get(&flat).is_none() { continue; }
                    let traditional = relative("Properties/launchSettings.json");
                    ("--file", if tree.get(&traditional).is_some() { traditional } else { flat })
                }
                Some((_, suffix @ ("csproj" | "fsproj" | "vbproj"))) => {
                    let visual_basic = suffix == "vbproj";
                    let competing = tree.entries().keys().filter(|candidate| {
                        let (parent, file) = candidate.rsplit_once('/').unwrap_or(("", candidate));
                        parent == folder && file.rsplit_once('.').is_some_and(|(_, suffix)| {
                            if visual_basic { suffix == "vbproj" } else { matches!(suffix, "csproj" | "fsproj") }
                        })
                    }).take(2).count();
                    if competing != 1 { continue; }
                    let settings = if visual_basic { "My Project" } else { "Properties" };
                    ("--project", relative(&format!("{settings}/launchSettings.json")))
                }
                _ => continue,
            };
            let Some(source) = text(tree, &settings).filter(|source| source.len() <= 262_144) else { continue };
            let Some(value) = launch_settings_json(source) else { continue };
            let Some(profiles) = value["profiles"].as_object() else { continue };
            let mut names = BTreeSet::new();
            let mut duplicate = BTreeSet::new();
            for name in profiles.keys().map(|name| name.to_lowercase()) {
                if !names.insert(name.clone()) { duplicate.insert(name); }
            }
            for (launch, definition) in profiles {
                let command = definition["commandName"].as_str();
                let executable = definition["executablePath"].as_str().filter(|value| {
                    !value.trim().is_empty() && !value.contains('\0')
                });
                if !matches!(command, Some("Project" | "Executable"))
                    || command == Some("Executable") && executable.is_none()
                    || launch.is_empty() || launch.starts_with('-') || launch.chars().any(char::is_control)
                    || duplicate.contains(&launch.to_lowercase())
                {
                    continue;
                }
                let mut profile = command_profile(
                    format!("dotnet:{path}:{launch}"),
                    format!("{path} · {launch}"),
                    vec!["dotnet".into(), "run".into(), flag.into(), format!("./{name}"),
                        "--launch-profile".into(), launch.clone()],
                    if folder.is_empty() { ".".into() } else { folder.into() },
                    &settings,
                );
                let target = match name.rsplit_once('.').map(|(_, extension)| extension) {
                    Some("csproj") => Some(("csharp", DebugBuildInput::Manifest(path.clone()))),
                    Some("fsproj") => Some(("fsharp", DebugBuildInput::Manifest(path.clone()))),
                    Some("vbproj") => Some(("vb", DebugBuildInput::Manifest(path.clone()))),
                    Some("cs") if flag == "--file" => Some(("csharp", DebugBuildInput::DotnetFile(path.clone()))),
                    _ => None,
                };
                profile.project_debug = target.and_then(|(language, input)| {
                    let mut debug = dotnet_project_debug(language, input, launch, definition)?;
                    if command == Some("Executable") {
                        // An explicit dotnet invocation can name a managed assembly.
                        // Native executables keep the SDK's Run action.
                        if !matches!(executable, Some("dotnet" | "dotnet.exe")) {
                            return None;
                        }
                        let args = dotnet_arguments(&debug.command_line)?;
                        let first = args.first()?;
                        if !first.to_ascii_lowercase().ends_with(".dll") && first != "$(TargetPath)" {
                            return None;
                        }
                        debug.executable_settings_dir = Some(settings.rsplit_once('/').map_or(".", |(dir, _)| dir).into());
                        debug.application_url = None;
                    }
                    Some(debug)
                });
                profile.can_debug = profile.project_debug.is_some();
                profile.declaration = Some(ProfileDeclaration {
                    path: settings.clone(), section: "profiles", key: launch.clone(),
                    identity_field: None, label: launch.clone(),
                });
                if command == Some("Project") && definition["launchBrowser"].as_bool() == Some(true) {
                    if let Some(route) = definition["launchUrl"].as_str().or_else(|| definition["launchUrl"].is_null().then_some(""))
                        .filter(|route| route.len() <= 2048 && !route.chars().any(char::is_control) && !route.contains("$("))
                    {
                        profile.browser_on_listen = Some(route.into());
                    }
                }
                add_dotnet_project_choices(&mut found, profile, &format!("dotnet-framework:{path}:{launch}"), &frameworks, &configurations, &platforms);
            }
        }
        Ok(found)
    }
}

</storycode:copy>
<a id="f-01e001976095-impl-Provider-for-PackageScripts"></a>
### `impl-Provider for PackageScripts`

Package scripts use the manager selected by the captured manifest or lockfile. An undeclared project with no recognized lockfile retains its npm profiles. Conflicting evidence suppresses inferred profiles, while explicit launch profiles remain available.

<storycode:copy id="f-01e001976095-impl-Provider-for-PackageScripts">
impl Provider for PackageScripts {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        use hick_project_env::providers::node;
        let mut found = vec![];
        for path in tree
            .entries()
            .keys()
            .filter(|p| p.as_str() == "package.json" || p.ends_with("/package.json"))
        {
            let Some(source) = text(tree, path) else {
                continue;
            };
            let manifest: serde_json::Value =
                serde_json::from_str(source).map_err(|e| format!("Cannot read {path}: {e}"))?;
            let cwd = path.rsplit_once('/').map_or(".", |(p, _)| p);
            let Ok(manager) = node::resolve(&manifest, |lock| {
                let lock = if cwd == "." { lock.to_owned() } else { format!("{cwd}/{lock}") };
                tree.get(&lock).is_some_and(|entry| entry.kind == hick_lang::EntryKind::File)
            }) else {
                continue;
            };
            let manager = manager.unwrap_or("npm");
            if !node::managers().iter().any(|entry| entry.name == manager) {
                continue;
            }
            if let Some(scripts) = manifest["scripts"].as_object() {
                for name in scripts.keys().filter(|name| !name.is_empty() && !name.starts_with('-')) {
                    let mut script = profile(
                        format!("{manager}:{path}:{name}"),
                        format!("{cwd} · {manager} run {name}"),
                        None,
                        vec![manager.into(), "run".into(), name.clone()],
                        cwd.into(),
                        "package script",
                    );
                    script.declaration = Some(ProfileDeclaration {
                        path: path.clone(), section: "scripts", key: name.clone(),
                        identity_field: None, label: name.clone(),
                    });
                    found.push(script);
                }
            }
        }
        Ok(found)
    }
}

#[cfg(test)]
mod package_provider_tests {
    use super::*;

    #[test]
    fn dotnet_profiles_use_named_sdk_project_launches_from_captured_inputs() {
        let mut tree = PhysicalSources::default();
        tree.insert("app/Space Name.csproj", hick_lang::ProjectEntry::file(b"<Project />".to_vec())).unwrap();
        tree.insert("app/Properties/launchSettings.json", hick_lang::ProjectEntry::file(br#"{
          // Keep the URL string intact.
          "profiles": {
            "Local web": {"commandName": "Project", "applicationUrl":"http://localhost:5555","launchBrowser":true,"launchUrl":"docs",},
            "Docker": {"commandName":"Docker"},
            "Duplicate": {"commandName":"Project"},
            "duplicate": {"commandName":"Project"},
          },
        }"#.to_vec())).unwrap();
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 1);
        assert!(profiles[0].can_debug);
        assert_eq!(profiles[0].browser_on_listen.as_deref(), Some("docs"));
        let debug = profiles[0].project_debug.as_ref().unwrap();
        assert!(matches!(&debug.input, DebugBuildInput::Manifest(path) if path == "app/Space Name.csproj"));
        assert_eq!(debug.process_options(&BTreeMap::new()).unwrap().1["ASPNETCORE_URLS"], "http://localhost:5555");
        assert_eq!(profiles[0].definition.cwd, "app");
        assert_eq!(profiles[0].definition.command, ["dotnet", "run", "--project", "./Space Name.csproj", "--launch-profile", "Local web"]);
        tree.insert("app/Other.csproj", hick_lang::ProjectEntry::file(b"<Project />".to_vec())).unwrap();
        assert!(DotnetProfiles.discover(&tree).unwrap().is_empty());
    }

    #[test]
    fn dotnet_managed_languages_use_their_own_manifest_and_adapter_route() {
        let mut tree = PhysicalSources::default();
        for (path, contents) in [
            ("fs/App.fsproj", "<Project />"),
            ("fs/Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
            ("vb/App.vbproj", "<Project />"),
            ("vb/My Project/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(contents.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        for (profile, (language, manifest, source)) in profiles.iter().zip([
            ("fsharp", "fs/App.fsproj", "Program.fs"), ("vb", "vb/App.vbproj", "Program.vb"),
        ]) {
            let target = profile.project_debug.as_ref().unwrap();
            assert_eq!(target.language, language);
            assert!(matches!(&target.input, DebugBuildInput::Manifest(path) if path == manifest));
            assert_eq!(hick_dap::language_of(std::path::Path::new(source)), Some(language));
        }
        assert_eq!(profiles.len(), 2);
    }

    #[test]
    fn dotnet_executable_profiles_only_offer_managed_debug_for_an_assembly() {
        let mut tree = PhysicalSources::default();
        for (path, text) in [
            ("App.csproj", "<Project />"),
            ("Properties/launchSettings.json", r#"{"profiles":{
                "Managed":{"commandName":"Executable","executablePath":"dotnet","commandLineArgs":"bin/Debug/app.dll"},
                "Native":{"commandName":"Executable","executablePath":"printf"},
                "No path":{"commandName":"Executable"}
            }}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(text.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 2);
        assert!(profiles[0].project_debug.as_ref().unwrap().managed_executable());
        assert!(!profiles[1].can_debug);
        assert_eq!(profiles[1].definition.command.last().unwrap(), "Native");
    }

    #[test]
    fn dotnet_profiles_bind_run_and_debug_to_the_same_framework() {
        let mut tree = PhysicalSources::default();
        for (path, text) in [
            ("App.csproj", "<Project><PropertyGroup><TargetFrameworks>net8.0;net10.0</TargetFrameworks></PropertyGroup></Project>"),
            ("Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(text.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 2);
        for (profile, framework) in profiles.iter().zip(["net8.0", "net10.0"]) {
            assert!(profile.definition.id.ends_with(framework));
            assert_eq!(profile.project_debug.as_ref().unwrap().framework.as_deref(), Some(framework));
            assert!(profile.definition.command.ends_with(&["--framework".into(), framework.into()]));
        }
    }

    #[test]
    fn dotnet_launch_choices_bind_explicit_configurations_in_run_and_debug() {
        let mut tree = PhysicalSources::default();
        for (path, source) in [
            ("App.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFrameworks>net8.0;net10.0</TargetFrameworks><Configurations>Checked Build;checked build;$(Other);bad,flag</Configurations></PropertyGroup></Project>"#),
            ("Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(source.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 8);
        for prefix in ["dotnet-default:App.csproj", "dotnet-framework:App.csproj:Local"] {
            for framework in ["net8.0", "net10.0"] {
                let base_id = format!("{prefix}:{framework}");
                let explicit_id = format!("dotnet-config:{base_id}:Checked Build");
                assert!(profiles.iter().any(|item| item.definition.id == base_id));
                let item = profiles.iter().find(|item| item.definition.id == explicit_id).unwrap();
                let debug = item.project_debug.as_ref().unwrap();
                assert_eq!(debug.configuration.as_deref(), Some("Checked Build"));
                assert_eq!(debug.framework.as_deref(), Some(framework));
                assert!(item.definition.command.ends_with(&["--framework".into(), framework.into(),
                    "--configuration".into(), "Checked Build".into()]));
            }
        }
    }

    #[test]
    fn dotnet_launch_choices_keep_platform_options_with_configuration_and_framework() {
        let mut tree = PhysicalSources::default();
        for (path, source) in [
            ("App.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFrameworks>net8.0;net10.0</TargetFrameworks><Configurations>Checked</Configurations><Platforms>Any CPU;x64;X64;$(Invalid)</Platforms></PropertyGroup></Project>"#),
            ("Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(source.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 24);
        for target in ["dotnet-default:App.csproj", "dotnet-framework:App.csproj:Local"] {
            let base = format!("{target}:net10.0");
            assert!(profiles.iter().any(|profile| profile.definition.id == base));
            let selected = format!("dotnet-config:dotnet-platform:{base}:Any CPU:Checked");
            let profile = profiles.iter().find(|profile| profile.definition.id == selected).unwrap();
            assert!(profile.definition.command.ends_with(&["--framework".into(), "net10.0".into(),
                "--property:Platform=Any CPU".into(), "--configuration".into(), "Checked".into()]));
            let options = profile.project_debug.as_ref().unwrap().build_options();
            assert_eq!(options.platform, Some("Any CPU"));
            assert_eq!(options.configuration, Some("Checked"));
            assert_eq!(options.framework, Some("net10.0"));
        }
    }

    #[test]
    fn dotnet_defaults_select_only_executable_manifests_and_bind_frameworks() {
        let mut tree = PhysicalSources::default();
        for (path, source) in [
            ("app/Custom Name.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFrameworks>net8.0;net10.0</TargetFrameworks></PropertyGroup></Project>"#),
            ("app/Library.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Library</OutputType></PropertyGroup></Project>"#),
            ("web/App.csproj", r#"<Project Sdk="Microsoft.NET.Sdk.Web"/>"#),
            ("conditional/Maybe.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup Condition="'$(Configuration)' == 'Debug'"><OutputType>Exe</OutputType></PropertyGroup></Project>"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(source.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 3);
        for (profile, framework) in profiles.iter().zip(["net8.0", "net10.0"]) {
            assert_eq!(profile.definition.id, format!("dotnet-default:app/Custom Name.csproj:{framework}"));
            assert_eq!(profile.definition.cwd, "app");
            assert_eq!(profile.definition.command, ["dotnet", "run", "--project", "./Custom Name.csproj", "--no-launch-profile", "--framework", framework]);
            let debug = profile.project_debug.as_ref().unwrap();
            assert!(profile.can_debug);
            assert!(matches!(&debug.input, DebugBuildInput::Manifest(path) if path == "app/Custom Name.csproj"));
            assert_eq!(debug.framework.as_deref(), Some(framework));
            assert!(debug.process_options(&BTreeMap::new()).unwrap().1.is_empty());
        }
        assert_eq!(profiles[2].definition.id, "dotnet-default:web/App.csproj");
    }

    #[test]
    fn dotnet_debug_parses_process_arguments_without_a_shell() {
        assert_eq!(dotnet_arguments(r#"plain "two words" "" "quote\"here" $HOME"#).unwrap(),
            ["plain", "two words", "", "quote\"here", "$HOME"]);
    }

    #[test]
    fn dotnet_debug_resolves_working_directory_from_the_project_folder() {
        let folder = std::env::temp_dir().join("nested");
        let project_dir = format!("{}{sep}", folder.display(), sep = std::path::MAIN_SEPARATOR);
        for raw in ["data", "$(ProjectDir)/data"] {
            let target = dotnet_project_debug(
                "csharp", DebugBuildInput::Manifest("nested/App.csproj".into()), "Local",
                &serde_json::json!({"workingDirectory": raw}),
            ).unwrap();
            assert_eq!(target.expanded_working_directory(&folder, &folder,
                &BTreeMap::from([("projectdir".into(), project_dir.clone())])).unwrap(), folder.join("data"));
        }
    }

    #[test]
    fn dotnet_launch_expands_host_variables_before_splitting_arguments() {
        let target = dotnet_project_debug(
            "csharp", DebugBuildInput::Manifest("App.csproj".into()), "Name %VALUE%",
            &serde_json::json!({
                "commandLineArgs": "\"%VALUE%\" %ABSENT% $VALUE",
                "environmentVariables": {"RESULT": "start-%VALUE%-%ABSENT%"},
                "applicationUrl": "http://localhost:5555",
            }),
        ).unwrap();
        let (args, env) = target.process_options_with(&BTreeMap::new(), &|key| (key == "VALUE").then(|| "two words".into())).unwrap();
        assert_eq!(args, ["two words", "%ABSENT%", "$VALUE"]);
        assert_eq!(env["RESULT"], "start-two words-%ABSENT%");
        assert_eq!(env["DOTNET_LAUNCH_PROFILE"], "Name %VALUE%");
    }

    #[test]
    fn dotnet_launch_expands_simple_evaluated_properties() {
        let target = dotnet_project_debug(
            "csharp", DebugBuildInput::Manifest("App.csproj".into()), "Local",
            &serde_json::json!({
                "commandLineArgs": "\"$(Message)\"",
                "environmentVariables": {"RESULT": "$(Configuration)-$(MESSAGE)"},
                "applicationUrl": "http://localhost:$(Port)",
            }),
        ).unwrap();
        let properties = BTreeMap::from([
            ("message".into(), "two words".into()), ("configuration".into(), "Debug".into()),
            ("port".into(), "5555".into()),
        ]);
        let (args, env) = target.process_options_with(&properties, &|_| None).unwrap();
        assert_eq!(args, ["two words"]);
        assert_eq!(env["RESULT"], "Debug-two words");
        assert_eq!(env["ASPNETCORE_URLS"], "http://localhost:5555");
        assert!(dotnet_property_names("$([System.IO.File]::ReadAllText('secret'))").is_none());
    }

    #[test]
    fn dotnet_file_profiles_follow_sdk_settings_precedence() {
        let mut tree = PhysicalSources::default();
        for (path, content) in [
            ("scripts/App.cs", "System.Console.WriteLine(1);"),
            ("scripts/App.run.json", r#"{"profiles":{"Flat":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(content.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert!(matches!(&profiles[0].project_debug.as_ref().unwrap().input,
            DebugBuildInput::DotnetFile(path) if path == "scripts/App.cs"));
        assert_eq!(profiles[0].definition.command, ["dotnet", "run", "--file", "./App.cs", "--launch-profile", "Flat"]);
        tree.insert("scripts/Properties/launchSettings.json", hick_lang::ProjectEntry::file(
            br#"{"profiles":{"Traditional":{"commandName":"Project"}}}"#.to_vec()
        )).unwrap();
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 1);
        assert_eq!(profiles[0].definition.command.last().unwrap(), "Traditional");
    }

    #[test]
    fn launch_profiles_use_captured_manager_evidence() {
        let mut tree = PhysicalSources::default();
        tree.insert("app/package.json", hick_lang::ProjectEntry::file(
            br#"{"scripts":{"dev":"fixture","--help":"fixture"}}"#.to_vec(),
        )).unwrap();
        tree.insert("app/bun.lock", hick_lang::ProjectEntry::file(Vec::new())).unwrap();
        let profiles = PackageScripts.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 1);
        assert_eq!(profiles[0].definition.command, ["bun", "run", "dev"]);
        assert_eq!(profiles[0].definition.cwd, "app");
        tree.insert("app/pnpm-lock.yaml", hick_lang::ProjectEntry::file(Vec::new())).unwrap();
        assert!(PackageScripts.discover(&tree).unwrap().is_empty());
    }
}

</storycode:copy>
<a id="f-01e001976095-impl-Provider-for-PythonTests"></a>
### `impl-Provider for PythonTests`

<storycode:copy id="f-01e001976095-impl-Provider-for-PythonTests">
impl Provider for PythonTests {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        let mut found = vec![];
        for path in tree.entries().keys().filter(|p| p.ends_with(".py")) {
            let Some(source) = text(tree, path) else {
                continue;
            };
            for line in source.lines() {
                let Some(name) = line
                    .strip_prefix("def ")
                    .or_else(|| line.strip_prefix("async def "))
                    .and_then(|s| s.split_once('(').map(|s| s.0))
                else {
                    continue;
                };
                if name.starts_with("test_")
                    && name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
                {
                    found.push(profile(
                        format!("pytest:{path}:{name}"),
                        format!("{path}::{name}"),
                        None,
                        vec![
                            "python3".into(),
                            "-m".into(),
                            "pytest".into(),
                            format!("{path}::{name}"),
                        ],
                        root(),
                        "test",
                    ));
                }
            }
        }
        Ok(found)
    }
}
</storycode:copy>
<a id="f-01e001976095-discover_with"></a>
### `discover_with`

<storycode:copy id="f-01e001976095-discover_with">
pub fn discover_with(
    tree: &dyn SourceInventory,
    providers: &[&dyn Provider],
) -> Result<Vec<Profile>, String> {
    let mut found = BTreeMap::new();
    for provider in providers {
        for profile in provider.discover(tree)? {
            validate(&profile.definition, tree, &profile.origin)?;
            found.insert(profile.definition.id.clone(), profile);
        }
    }
    if let Some(source) = text(tree, CONFIG) {
        let config: Config =
            serde_json::from_str(source).map_err(|e| format!("Fix {CONFIG}: {e}"))?;
        if config.version != 1 {
            return Err(format!(
                "{CONFIG} needs version 1; found {}",
                config.version
            ));
        }
        let mut ids = BTreeSet::new();
        for definition in config.profiles {
            if !ids.insert(definition.id.clone()) {
                return Err(format!(
                    "Duplicate launch profile {} in {CONFIG}; give each profile a unique id",
                    definition.id
                ));
            }
            validate(&definition, tree, CONFIG)?;
            let can_debug = definition.attach.is_some() || definition
                .program
                .as_ref()
                .is_some_and(|p| hick_dap::language_of(std::path::Path::new(p)).is_some());
            found.insert(
                definition.id.clone(),
                Profile {
                    declaration: Some(ProfileDeclaration {
                        path: CONFIG.into(), section: "profiles", key: definition.id.clone(),
                        identity_field: Some("id"), label: definition.name.clone(),
                    }),
                    definition,
                    origin: CONFIG.into(),
                    can_debug,
                    project_debug: None,
                    browser_on_listen: None,
                },
            );
        }
    } else if tree.get(CONFIG).is_some() {
        return Err(format!(
            "{CONFIG} must be a UTF-8 regular file. Replace its symlink or binary contents."
        ));
    }
    let result: Vec<_> = found.into_values().collect();
    if result.iter().filter(|p| p.definition.default).count() > 1 {
        return Err(format!("Choose only one default profile in {CONFIG}"));
    }
    Ok(result)
}
</storycode:copy>
<a id="f-01e001976095-discover"></a>
### `discover`

<storycode:copy id="f-01e001976095-discover">
pub fn discover(tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
    discover_with(tree, &[&Applications, &PackageScripts, &PythonTests, &DotnetProfiles])
}
</storycode:copy>
<a id="f-01e001976095-select"></a>
### `select`

<storycode:copy id="f-01e001976095-select">
pub fn select(tree: &dyn SourceInventory, id: Option<&str>) -> Result<Profile, String> {
    let profiles = discover(tree)?;
    if let Some(id) = id {
        return profiles.into_iter().find(|p| p.definition.id == id).ok_or_else(|| format!("Launch profile {id} is absent from this project version. Choose another profile."));
    }
    if let Some(default) = profiles.iter().find(|p| p.definition.default) {
        return Ok(default.clone());
    }
    let apps: Vec<_> = profiles.iter().filter(|p| p.can_debug && p.project_debug.is_none()).collect();
    if apps.len() == 1 {
        return Ok(apps[0].clone());
    }
    Err(format!(
        "{} launch targets found. Choose a launch profile, or add one in {CONFIG}.",
        profiles.len()
    ))
}
</storycode:copy>
<a id="f-01e001976095-validate"></a>
### `validate`

<storycode:copy id="f-01e001976095-validate">
fn validate(p: &Definition, tree: &dyn SourceInventory, origin: &str) -> Result<(), String> {
    let fail = |message: &str| format!("Launch profile {} from {origin}: {message}", p.id);
    if p.id.trim().is_empty() || p.name.trim().is_empty() {
        return Err(fail("id and name cannot be empty"));
    }
    if usize::from(p.program.is_some()) + usize::from(!p.command.is_empty()) + usize::from(p.attach.is_some()) != 1 {
        return Err(fail("specify exactly one of program, command or attach"));
    }
    if p.debug.is_some() && p.program.as_deref()
        .is_none_or(|path| hick_dap::language_of(std::path::Path::new(path)).is_none()) {
        return Err(fail("debug options require a debuggable program profile"));
    }
    if let Some(attach) = &p.attach {
        match attach {
            AttachTarget::Endpoint(endpoint) => {
                if endpoint.port == 0 || !endpoint.arguments.is_object()
                    || serde_json::to_vec(&endpoint.arguments).map_or(true, |bytes| bytes.len() > 64 * 1024) {
                    return Err(fail("attach needs a nonzero loopback DAP port and an argument object within 64 KiB"));
                }
            }
            AttachTarget::Process(process) => {
                if hick_plugins::process_attach(&process.language).is_none() {
                    return Err(fail("the selected language does not support local process attachment"));
                }
            }
        }
        if !p.args.is_empty() || !p.env.is_empty() || !p.build.is_empty() || p.artifact.is_some() {
            return Err(fail("attach cannot build, launch arguments, inject an environment or select an artifact"));
        }
    }
    if let Some(path) = &p.program {
        tree.validate_path(path).map_err(|e| fail(&e))?;
        if tree.get(path).is_none_or(|e| e.kind != EntryKind::File) {
            return Err(fail(
                "program must name a regular file in this project version",
            ));
        }
    }
    if let Some(path) = &p.artifact {
        tree.validate_path(path).map_err(|e| fail(&e))?;
    }
    if p.cwd != "." {
        tree.validate_path(&p.cwd).map_err(|e| fail(&e))?;
    }
    if p.command.first().is_some_and(|s| s.is_empty())
        || p.build.first().is_some_and(|s| s.is_empty())
    {
        return Err(fail("command/build executable cannot be empty"));
    }
    if p.args
        .iter()
        .chain(p.command.iter())
        .chain(p.build.iter())
        .any(|s| s.contains('\0'))
    {
        return Err(fail("arguments cannot contain NUL bytes"));
    }
    if p.env.iter().any(|(k, v)| {
        k.is_empty()
            || k.starts_with(char::is_numeric)
            || !k.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
            || v.contains('\0')
    }) {
        return Err(fail("environment names/values are invalid"));
    }
    Ok(())
}
</storycode:copy>
<a id="f-01e001976095-impl-Profile"></a>
### `impl-Profile`

<storycode:copy id="f-01e001976095-impl-Profile">
impl Profile {
    pub fn run_argv(&self, root: &std::path::Path) -> Result<Vec<String>, String> {
        let d = &self.definition;
        if d.attach.is_some() { return Err("Attach profiles connect through Debug; they do not launch a Run process".into()); }
        let mut argv = if let Some(artifact) = &d.artifact {
            let artifact = root.join(artifact).to_string_lossy().into_owned();
            if d.program.as_deref().is_some_and(|p| matches!(hick_plugins::routing::language_id(p), Some("csharp" | "fsharp" | "vb"))) {
                vec!["dotnet".into(), artifact]
            } else {
                vec![artifact]
            }
        } else if let Some(path) = &d.program {
            let absolute = root.join(path);
            if let Some(command) = hick_plugins::routing::script_runner(std::path::Path::new(path)) {
                let mut argv = command(&absolute);
                argv.extend(d.args.iter().cloned());
                return Ok(argv);
            }
            let absolute = absolute.to_string_lossy().into_owned();
            match hick_dap::language_of(std::path::Path::new(path)) {
                Some("python") => vec!["python3".into(), absolute.clone()],
                Some("javascript") => vec!["node".into(), absolute.clone()],
                Some("rust") => vec!["cargo".into(), "run".into(), "--".into()],
                Some("go") => vec!["go".into(), "run".into(), absolute.clone()],
                Some("java") => vec!["java".into(), absolute.clone()],
                Some("ruby") => vec!["ruby".into(), "--".into(), absolute.clone()],
                Some("csharp" | "fsharp" | "vb") => vec!["dotnet".into(), "run".into(), "--".into()],
                _ => {
                    return Err(format!(
                        "No runner for {path}. Configure command in {CONFIG}."
                    ));
                }
            }
        } else {
            d.command.clone()
        };
        argv.extend(d.args.clone());
        Ok(argv)
    }
}
</storycode:copy>

### Assemble `crates/hick-debug/src/launch_profiles.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-debug/src/launch_profiles.rs"><storycode:paste select="#f-01e001976095-CONFIG"/><storycode:paste select="#f-01e001976095-Definition"/><storycode:paste select="#f-01e001976095-root"/><storycode:paste select="#f-01e001976095-Profile"/><storycode:paste select="#f-01e001976095-Config"/><storycode:paste select="#f-01e001976095-Provider"/><storycode:paste select="#f-01e001976095-Applications"/><storycode:paste select="#f-01e001976095-PackageScripts"/><storycode:paste select="#f-01e001976095-PythonTests"/><storycode:paste select="#f-01e001976095-profile"/><storycode:paste select="#f-01e001976095-command_profile"/><storycode:paste select="#f-01e001976095-text"/><storycode:paste select="#f-01e001976095-impl-Provider-for-Applications"/><storycode:paste select="#dotnet-launch-settings"/><storycode:paste select="#f-01e001976095-impl-Provider-for-PackageScripts"/><storycode:paste select="#f-01e001976095-impl-Provider-for-PythonTests"/><storycode:paste select="#f-01e001976095-discover_with"/><storycode:paste select="#f-01e001976095-discover"/><storycode:paste select="#f-01e001976095-select"/><storycode:paste select="#f-01e001976095-validate"/><storycode:paste select="#f-01e001976095-impl-Profile"/></storycode:file>

<a id="output-97a426cc0869"></a>
## `crates/hickory-cli/src/serve/launch_profiles.rs`

Related contracts: [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-97a426cc0869-Query"></a>
### `Query`

Discovery starts no process. Run uses the same resolved profile as Debug.

<storycode:copy id="f-97a426cc0869-Query">
//! Discovery starts no process. Run uses the same resolved profile as Debug.
use super::{
    LocalState,
    api::{ApiError, ApiResult},
};
use crate::debug_sessions::{ProfileSelection, Registry};
use axum::{Json, extract::State};
use serde::Deserialize;
use serde_json::{Value, json};

#[derive(Deserialize)]
pub struct Query {
    pub uri: String,
    #[serde(default = "current")]
    pub project: String,
    pub program: Option<String>,
    pub expected_source: Option<String>,
    pub expected_document: Option<String>,
    pub inspect_processes_for: Option<String>,
}
</storycode:copy>
<a id="f-97a426cc0869-current"></a>
### `current`

The private workspace store remembers the selected ID after an accepted Run
or workspace Debug start. Run and Debug keep separate entries keyed by the
source and its selected program. Captured project URLs and old revisions use
only the frontend's transient choice. Reading a preference grants no launch
authority. A fresh catalog and fingerprint are required, including when a
stored profile disappeared.

<storycode:copy id="f-97a426cc0869-current">
fn current() -> String {
    "new".into()
}

fn preference_key(uri: &str, project: &str, program: Option<&str>) -> Option<String> {
    use sha2::{Digest, Sha256};
    if project != "new" || !uri.starts_with("hick:///") {
        return None;
    }
    let key = serde_json::to_vec(&(uri, program)).ok()?;
    Some(format!("{:x}", Sha256::digest(key)))
}

#[derive(Clone, Copy)]
pub(super) enum PreferenceMode {
    Run,
    Debug,
}

fn preference_path(directory: &std::path::Path, key: &str, mode: PreferenceMode) -> std::path::PathBuf {
    let suffix = match mode {
        PreferenceMode::Run => "run",
        PreferenceMode::Debug => "debug",
    };
    directory.join("launch-preferences").join(format!("{key}.{suffix}"))
}

fn read_preference(path: &std::path::Path) -> Option<String> {
    use std::io::Read;
    let mut bytes = Vec::new();
    std::fs::File::open(path).ok()?.take(65_537).read_to_end(&mut bytes).ok()?;
    if bytes.is_empty() || bytes.len() > 65_536 {
        return None;
    }
    serde_json::from_slice(&bytes).ok()
}

fn write_preference(path: &std::path::Path, id: &str) -> anyhow::Result<()> {
    let bytes = serde_json::to_vec(id)?;
    if bytes.len() <= 65_536 {
        super::store::write_atomic(path, &bytes)?;
    }
    Ok(())
}

pub(super) fn remember_profile(
    workspace: &std::path::Path, uri: &str, project: &str, program: Option<&str>,
    mode: PreferenceMode, id: &str,
) {
    let Some(key) = preference_key(uri, project, program) else { return; };
    let result = hickory_workspace::WorkspaceStore::project_directory(workspace)
        .and_then(|directory| write_preference(&preference_path(&directory, &key, mode), id));
    if let Err(error) = result {
        log::warn!("could not remember launch profile: {error}");
    }
}

fn previous_profiles(root: &std::path::Path, query: &Query) -> Value {
    let Some(key) = preference_key(&query.uri, &query.project, query.program.as_deref()) else {
        return Value::Null;
    };
    let Ok(directory) = hickory_workspace::WorkspaceStore::project_directory(root) else {
        return Value::Null;
    };
    json!({
        "run": read_preference(&preference_path(&directory, &key, PreferenceMode::Run)),
        "debug": read_preference(&preference_path(&directory, &key, PreferenceMode::Debug)),
    })
}

#[cfg(test)]
#[test]
fn saved_launch_preferences_keep_source_program_and_mode_separate() {
    let fixture = tempfile::tempdir().unwrap();
    let uri = "hick:///chapter.md";
    let key = preference_key(uri, "new", Some("app.cs")).unwrap();
    let run = preference_path(fixture.path(), &key, PreferenceMode::Run);
    let debug = preference_path(fixture.path(), &key, PreferenceMode::Debug);
    assert!(read_preference(&run).is_none());
    write_preference(&run, "run-id").unwrap();
    write_preference(&debug, "debug-id").unwrap();
    write_preference(&run, "new-run").unwrap();
    assert_eq!(read_preference(&run).as_deref(), Some("new-run"));
    assert_eq!(read_preference(&debug).as_deref(), Some("debug-id"));
    assert_ne!(preference_key(uri, "new", Some("second.cs")).unwrap(), key);
    assert_ne!(preference_key("hick:///other.md", "new", Some("app.cs")).unwrap(), key);
    assert!(preference_key("hick-project:///capture/app.cs", "new", None).is_none());
    assert!(preference_key(uri, "old", None).is_none());
    std::fs::write(&run, b"partial").unwrap();
    assert!(read_preference(&run).is_none());
}

</storycode:copy>
<a id="f-97a426cc0869-context"></a>
### `context`

<storycode:copy id="f-97a426cc0869-context">
fn context(
    state: &LocalState,
    query: &Query,
) -> anyhow::Result<crate::debug_sessions::LaunchContext> {
    let context = Registry::with_projects(state.lsp.projects(), state.index.root().into())
        .launch_context(
            state.index.root(),
            &query.uri,
            &query.project,
            query.program.as_deref(),
        )?;
    context.check_expected(
        query.expected_source.as_deref(),
        query.expected_document.as_deref(),
    )?;
    Ok(context)
}
</storycode:copy>
<a id="f-97a426cc0869-list"></a>
### `list`

Debug launches require scoped startup and observation replies. Advertise that
implemented wire contract in the read-only catalog so a newer frontend can refuse
an older engine before starting a process it cannot safely identify. Ordinary
Run profiles remain independent of this debugger capability.

A recorded message fence already has one selected program. Report the wire
capability for its pinned message address so the same guarded Start can be used
without inventing a workspace Run or attach profile for the message.

<storycode:copy id="f-97a426cc0869-list">
pub async fn list(
    State(state): State<LocalState>,
    Json(query): Json<Query>,
) -> ApiResult<Json<Value>> {
    if query.uri.starts_with("hick-project:///") {
        let uri = tower_lsp::lsp_types::Url::parse(&query.uri)
            .map_err(|error| ApiError::bad_request(error.to_string()))?;
        let (id, path, context) = state.lsp.projects().get(&uri).map_err(ApiError::not_found)?;
        if let Some(program) = &context.recorded_fence {
            if path != hick_lsp::ProjectContext::RECORDED_MESSAGE || query.project != "new"
                || query.program.as_ref().is_some_and(|target| target != program)
            {
                return Err(ApiError::conflict("Choose the exact recorded message fence again before Debug."));
            }
            // The ordinary profile selection endpoint grants no authority for
            // this source. Only the recorded-fence Start path can materialize it.
            return Ok(Json(json!({"debug_protocol":3,"notices":[],"profiles":[],"fingerprint":id,
                "viewed":query.uri,"workspace":state.index.root(),"configuration":crate::launch_profiles::CONFIG})));
        }
    }
    tokio::task::spawn_blocking(move || {
        let context = context(&state, &query).map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
        let profiles = context.profiles().map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
        let profiles = profiles.iter().map(|profile| {
            let mut value = json!(profile);
            // Fence execution uses its dedicated command and optional compiler.
            value["can_run"] = json!(profile.definition.id != "fence-debug"
                && profile.run_argv(&context.root).is_ok());
            value
        }).collect::<Vec<_>>();
        let languages = context.process_attach_languages();
        let discovery_languages: Vec<_> = languages.iter().copied()
            .filter(|language| hick_plugins::process_discovery(language).is_some()).collect();
        let processes = if let Some(language) = &query.inspect_processes_for {
            if !discovery_languages.contains(&language.as_str()) {
                return Err(ApiError::bad_request("Process discovery is unavailable for this language and context"));
            }
            let discover = hick_plugins::process_discovery(language).expect("advertised discovery");
            Some(discover(None).map_err(|e| ApiError::unprocessable(e.to_string()))?)
        } else {
            None
        };
        let previous = previous_profiles(&context.root, &query);
        Ok(Json(json!({"debug_protocol":3,"test_debug_protocol":1,"notices":context.notices(),"previous_profiles":previous,
            "profiles":profiles,"process_attach_languages":languages,"process_discovery_languages":discovery_languages,"processes":processes,"fingerprint":context.fingerprint(),"viewed":context.viewed,
            "workspace":state.index.root(),"configuration":crate::launch_profiles::CONFIG})))
    })
    .await
    .map_err(|error| ApiError::internal(error.to_string()))?
}
</storycode:copy>
<a id="f-97a426cc0869-Run"></a>
### `Run`

<storycode:copy id="f-97a426cc0869-Run">
#[derive(Deserialize)]
pub struct Run {
    #[serde(flatten)]
    pub context: Query,
    pub profile: ProfileSelection,
}
</storycode:copy>
<a id="f-97a426cc0869-run"></a>
### `run`

<storycode:copy id="f-97a426cc0869-run">
pub async fn run(State(state): State<LocalState>, Json(body): Json<Run>) -> ApiResult<Json<Value>> {
    let prep_state = state.clone();
    let (workspace, profile, root, scratch, root_lease, query) = tokio::task::spawn_blocking(move || {
        let root_lease = prep_state.resource_root.check(prep_state.index.root()).map_err(anyhow::Error::msg)?.to_owned();
        let context = context(&prep_state, &body.context)?;
        let profile = context.selected(&body.profile)?;
        anyhow::ensure!(profile.definition.attach.is_none(), "Use Debug to attach to a running process");
        let (root, scratch) = context.prepare()?;
        Ok::<_, anyhow::Error>((context.root, profile, root, scratch, root_lease, body.context))
    })
    .await
    .map_err(|error| ApiError::internal(error.to_string()))?
    .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    if state.resource_root.check(state.index.root()).map_err(ApiError::conflict)? != root_lease {
        return Err(ApiError::conflict("Workspace changed during launch preparation. Choose the profile again."));
    }
    let session = open_run(&state, &profile, &workspace, &root, scratch, None)
        .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    if state.resource_root.check(state.index.root()).is_ok_and(|lease| lease == root_lease) {
        remember_profile(&workspace, &query.uri, &query.project, query.program.as_deref(),
            PreferenceMode::Run, &profile.definition.id);
    }
    Ok(Json(json!(session)))
}
</storycode:copy>
<a id="f-97a426cc0869-open_run"></a>
### `open_run`

A terminal is the single Run mechanism for both profiles and test gutters.

<storycode:copy id="f-97a426cc0869-open_run">
/// A terminal is the single Run mechanism for both profiles and test gutters.
pub(super) fn open_run(
    state: &LocalState,
    profile: &crate::launch_profiles::Profile,
    workspace: &std::path::Path,
    root: &std::path::Path,
    scratch: Option<tempfile::TempDir>,
    title: Option<String>,
) -> anyhow::Result<hick_term::SessionSummary> {
    anyhow::ensure!(profile.definition.attach.is_none(), "Choose Debug for an attach profile; Run cannot launch an external target");
    let root_lease=state.resource_root.check(state.index.root()).map_err(anyhow::Error::msg)?;
    let cwd = crate::debug_sessions::safe_cwd(root, &profile.definition.cwd)?;
    let mut argv = profile.run_argv(root).map_err(anyhow::Error::msg)?;
    if argv.first().is_some_and(|s| s == "python3")
        && let Some(python) = hick_project_env::python_interpreter(workspace, workspace)
    {
        argv[0] = python.to_string_lossy().into_owned();
    }
    let command = terminal_command(profile, &argv);
    if state.resource_root.check(state.index.root()).map_err(anyhow::Error::msg)?!=root_lease{anyhow::bail!("Workspace changed before process dispatch; no process was started.");}
    let session = state.terminals.open(hick_term::SessionSpec {
        title: title.unwrap_or_else(|| format!("Run {}", profile.definition.name)),
        cwd,
        argv: command,
        monitor: false,
    })?;
    let summary = session.summary();
    // The captured tree lives until the actual terminal child exits, even
    // if the pane or its originating comparison is closed.
    tokio::spawn(async move {
        let _scratch = scratch;
        loop {
            if session.exit_code().is_some() {
                break;
            }
            tokio::time::sleep(std::time::Duration::from_millis(100)).await;
        }
    });
    Ok(summary)
}
</storycode:copy>
<a id="f-97a426cc0869-terminal_command"></a>
### `terminal_command`

<storycode:copy id="f-97a426cc0869-terminal_command">
fn terminal_command(profile: &crate::launch_profiles::Profile, argv: &[String]) -> Vec<String> {
    let d = &profile.definition;
    #[cfg(not(windows))]
    {
        let quote = |s: &str| format!("'{}'", s.replace('\'', "'\\''"));
        let command = |args: &[String]| args.iter().map(|s| quote(s)).collect::<Vec<_>>().join(" ");
        let mut script = "set -e\n".to_owned();
        for (key, value) in &d.env {
            script.push_str(&format!("export {key}={}\n", quote(value)));
        }
        if !d.build.is_empty() {
            script.push_str(&format!("{}\n", command(&d.build)));
        }
        script.push_str(&format!("exec {}", command(argv)));
        vec!["sh".into(), "-c".into(), script]
    }
    #[cfg(windows)]
    {
        let quote = |s: &str| format!("'{}'", s.replace('\'', "''"));
        let command = |args: &[String]| {
            format!(
                "& {}",
                args.iter().map(|s| quote(s)).collect::<Vec<_>>().join(" ")
            )
        };
        let mut script = "$ErrorActionPreference='Stop';\n".to_owned();
        for (key, value) in &d.env {
            script.push_str(&format!("$env:{key}={};\n", quote(value)));
        }
        if !d.build.is_empty() {
            script.push_str(&format!(
                "{}; if ($LASTEXITCODE -ne 0) {{ exit $LASTEXITCODE }};\n",
                command(&d.build)
            ));
        }
        script.push_str(&format!("{}; exit $LASTEXITCODE", command(argv)));
        vec![
            "powershell.exe".into(),
            "-NoProfile".into(),
            "-Command".into(),
            script,
        ]
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/launch_profiles.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/launch_profiles.rs"><storycode:paste select="#f-97a426cc0869-Query"/><storycode:paste select="#f-97a426cc0869-current"/><storycode:paste select="#f-97a426cc0869-context"/><storycode:paste select="#f-97a426cc0869-list"/><storycode:paste select="#f-97a426cc0869-Run"/><storycode:paste select="#f-97a426cc0869-run"/><storycode:paste select="#f-97a426cc0869-open_run"/><storycode:paste select="#f-97a426cc0869-terminal_command"/></storycode:file>

<a id="output-7149d905428b"></a>
## `crates/hickory-cli/tests/launch_profiles.rs`

Related contracts: [Launch profiles choose targets within the viewed project](contract.md).

<a id="f-7149d905428b-tree"></a>
### `tree`

<storycode:copy id="f-7149d905428b-tree">
use hick_lang::{ProjectEntry, ProjectTree};
use hickory_cli::launch_profiles::{self, Profile, Provider};

fn tree(files: &[(&str, &str)]) -> ProjectTree {
    let mut tree = ProjectTree::default();
    for (path, text) in files {
        tree.insert(path, ProjectEntry::file(text.as_bytes()))
            .unwrap();
    }
    tree
}
</storycode:copy>
<a id="f-7149d905428b-library_discovery_selects_the_calling_application_without_running_project_code"></a>
### `library_discovery_selects_the_calling_application_without_running_project_code`

<storycode:copy id="f-7149d905428b-library_discovery_selects_the_calling_application_without_running_project_code">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn library_discovery_selects_the_calling_application_without_running_project_code() {
    let tree = tree(&[
        ("app.py", "from library import greet\nprint(greet())\n"),
        ("library.py", "def greet():\n    return 'Hello'\n"),
    ]);
    let profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 1);
    assert_eq!(
        launch_profiles::select(&tree, None)
            .unwrap()
            .definition
            .program
            .as_deref(),
        Some("app.py")
    );
}

#[test]
fn fsharp_scripts_get_a_run_profile_without_a_project_or_debugger() {
    let tree = tree(&[
        ("nested/our script.fsx", "printfn \"hello\""),
        ("nested/Library.fsi", "module Library"),
    ]);
    let profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 1);
    let mut profile = profiles.into_iter().next().unwrap();
    assert_eq!(profile.definition.program.as_deref(), Some("nested/our script.fsx"));
    assert_eq!(profile.definition.cwd, "nested");
    assert!(!profile.can_debug);
    profile.definition.args = vec!["two words".into(), "".into()];
    let root = std::path::Path::new("owned workspace");
    let script = root.join("nested/our script.fsx");
    assert_eq!(profile.run_argv(root).unwrap(), ["dotnet", "fsi", "--exec", script.to_str().unwrap(), "--", "two words", ""]);
}

#[test]
fn lua_and_shell_scripts_use_their_own_runner_and_argument_boundary() {
    for (file, interpreter) in [
        ("nested/test script.LUA", "lua"),
        ("nested/test script.BASH", "bash"),
        ("nested/test script.sh", "sh"),
    ] {
        let inventory = tree(&[(file, "")]);
        let mut profile = launch_profiles::select(&inventory, Some(&format!("app:{file}"))).unwrap();
        assert_eq!(profile.definition.program.as_deref(), Some(file));
        assert_eq!(profile.definition.cwd, "nested");
        assert!(!profile.can_debug);
        profile.definition.args = vec!["--help".into(), "two words".into(), "".into()];
        let root = std::path::Path::new("fixture");
        assert_eq!(profile.run_argv(root).unwrap(), [
            interpreter, "--", root.join(file).to_str().unwrap(), "--help", "two words", "",
        ]);
    }
}

#[test]
fn java_source_discovery_offers_the_application_and_preserves_run_arguments() {
    let tree = tree(&[
        ("src/Main.java", "class Main { public static\nvoid main (String[] args) {} }"),
        ("src/Library.java", "class Library { static int value() { return 41; } }"),
    ]);
    let mut profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 1);
    let mut profile = profiles.pop().unwrap();
    assert_eq!(profile.definition.program.as_deref(), Some("src/Main.java"));
    assert!(profile.can_debug);
    profile.definition.args = vec!["two words".into(), "".into()];
    let root = std::path::Path::new("owned workspace");
    let source = root.join("src/Main.java");
    assert_eq!(profile.run_argv(root).unwrap(), ["java", source.to_str().unwrap(), "two words", ""]);
}
</storycode:copy>
<a id="f-7149d905428b-manual_profiles_share_discovery_override_by_id_and_keep_argument_boundaries"></a>
### `manual_profiles_share_discovery_override_by_id_and_keep_argument_boundaries`

<storycode:copy id="f-7149d905428b-manual_profiles_share_discovery_override_by_id_and_keep_argument_boundaries">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn manual_profiles_share_discovery_override_by_id_and_keep_argument_boundaries() {
    let source = r#"{"version":1,"profiles":[{"id":"app:app.py","name":"Greeting Ada","program":"app.py","args":["Ada Lovelace","$(touch no)","'quoted'"],"env":{"GREETING":"Hello"},"default":true}]}"#;
    let tree = tree(&[
        ("app.py", "print('hello')"),
        (launch_profiles::CONFIG, source),
    ]);
    let profile = launch_profiles::select(&tree, None).unwrap();
    assert_eq!(launch_profiles::discover(&tree).unwrap().len(), 1);
    assert_eq!(profile.origin, launch_profiles::CONFIG);
    assert_eq!(
        profile.run_argv(std::path::Path::new("/project")).unwrap(),
        vec![
            "python3",
            "/project/app.py",
            "Ada Lovelace",
            "$(touch no)",
            "'quoted'"
        ]
    );
    assert_eq!(profile.definition.env["GREETING"], "Hello");
}

#[test]
fn endpoint_attach_is_explicit_debug_only_and_cannot_launch_or_build() {
    let source = r#"{"version":1,"profiles":[{"id":"external","name":"External Python","attach":{"port":5678,"arguments":{"justMyCode":false}}}]}"#;
    let inventory = tree(&[(launch_profiles::CONFIG, source)]);
    let profile = launch_profiles::select(&inventory, Some("external")).unwrap();
    assert!(profile.can_debug);
    assert!(matches!(profile.definition.attach, Some(launch_profiles::AttachTarget::Endpoint(launch_profiles::AttachEndpoint { port: 5678, .. }))));
    assert!(profile.run_argv(std::path::Path::new("/unused")).unwrap_err().contains("Attach"));
    for extra in [serde_json::json!({"program":"app.py"}), serde_json::json!({"command":["echo","wrong"]}),
        serde_json::json!({"build":["echo","wrong"]}), serde_json::json!({"args":["wrong"]}),
        serde_json::json!({"env":{"A":"wrong"}}), serde_json::json!({"artifact":"app.py"}),
        serde_json::json!({"attach":{"port":0}}), serde_json::json!({"attach":{"port":5678,"host":"foreign"}}),
        serde_json::json!({"attach":{"port":5678,"arguments":[]}})] {
        let mut config: serde_json::Value = serde_json::from_str(source).unwrap();
        for (key,value) in extra.as_object().unwrap() { config["profiles"][0][key] = value.clone(); }
        let serialized = serde_json::to_string(&config).unwrap();
        let inventory = tree(&[(launch_profiles::CONFIG, &serialized), ("app.py", "print(1)")]);
        assert!(launch_profiles::discover(&inventory).is_err(), "accepted {extra}");
    }
}

#[test]
fn local_process_attach_is_explicit_and_requires_a_registered_adapter() {
    for (pid, language, accepted) in [
        (42, "csharp", true),
        (42, "fsharp", true),
        (42, "vb", true),
        (0, "csharp", false),
        (42, "python", false),
    ] {
        let config = serde_json::json!({"version":1,"profiles":[{
            "id":"local","name":"Attach to local app","attach":{"pid":pid,"language":language}
        }]}).to_string();
        let inventory = tree(&[(launch_profiles::CONFIG, &config)]);
        let selected = launch_profiles::select(&inventory, Some("local"));
        assert_eq!(selected.is_ok(), accepted, "{language} PID {pid}");
        if let Ok(profile) = selected {
            assert!(profile.can_debug);
            assert!(profile.run_argv(std::path::Path::new("/unused")).unwrap_err().contains("Attach"));
        }
    }
}
</storycode:copy>
<a id="f-7149d905428b-ambiguous_targets_require_a_choice_and_unknown_configuration_is_not_silently_ignored"></a>
### `ambiguous_targets_require_a_choice_and_unknown_configuration_is_not_silently_ignored`

<storycode:copy id="f-7149d905428b-ambiguous_targets_require_a_choice_and_unknown_configuration_is_not_silently_ignored">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn ambiguous_targets_require_a_choice_and_unknown_configuration_is_not_silently_ignored() {
    let mut tree = tree(&[("a.py", "print(1)"), ("b.py", "print(2)")]);
    assert!(
        launch_profiles::select(&tree, None)
            .unwrap_err()
            .contains("Choose a launch profile")
    );
    assert_eq!(
        launch_profiles::select(&tree, Some("app:b.py"))
            .unwrap()
            .definition
            .program
            .as_deref(),
        Some("b.py")
    );
    tree.insert(
        launch_profiles::CONFIG,
        ProjectEntry::file(
            br#"{"version":1,"profiles":[{"id":"x","name":"bad","program":"../outside.py"}]}"#
                .as_slice(),
        ),
    )
    .unwrap();
    assert!(
        launch_profiles::discover(&tree)
            .unwrap_err()
            .contains(launch_profiles::CONFIG)
    );
    tree.insert(
        launch_profiles::CONFIG,
        ProjectEntry::file(br#"{"version":1,"profiles":[],"unknown":true}"#.as_slice()),
    )
    .unwrap();
    assert!(
        launch_profiles::discover(&tree)
            .unwrap_err()
            .contains("unknown")
    );
}
</storycode:copy>
<a id="f-7149d905428b-manifest_scripts_and_test_definitions_become_run_only_targets"></a>
### `manifest_scripts_and_test_definitions_become_run_only_targets`

<storycode:copy id="f-7149d905428b-manifest_scripts_and_test_definitions_become_run_only_targets">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn manifest_scripts_and_test_definitions_become_run_only_targets() {
    let tree = tree(&[
        (
            "web/package.json",
            r#"{"scripts":{"dev":"vite","test":"vitest"}}"#,
        ),
        ("test_greeting.py", "def test_greet():\n    assert True\n"),
    ]);
    let profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 3);
    assert!(profiles.iter().all(|p| !p.can_debug));
    assert_eq!(
        profiles
            .iter()
            .find(|p| p.definition.id == "npm:web/package.json:dev")
            .unwrap()
            .definition
            .cwd,
        "web"
    );
    assert!(profiles.iter().any(
        |p| p.definition.command == ["python3", "-m", "pytest", "test_greeting.py::test_greet"]
    ));
}
</storycode:copy>
<a id="f-7149d905428b-ExampleProvider"></a>
### `ExampleProvider`

<storycode:copy id="f-7149d905428b-ExampleProvider">
struct ExampleProvider;
</storycode:copy>
<a id="f-7149d905428b-impl-Provider-for-ExampleProvider"></a>
### `impl-Provider for ExampleProvider`

<storycode:copy id="f-7149d905428b-impl-Provider-for-ExampleProvider">
impl Provider for ExampleProvider {
    fn discover(&self, _: &dyn launch_profiles::SourceInventory) -> Result<Vec<Profile>, String> {
        Ok(vec![launch_profiles::command_profile(
            "custom".into(),
            "Provider target".into(),
            vec!["tool".into(), "test".into()],
            ".".into(),
            "example provider",
        )])
    }
}
</storycode:copy>
<a id="f-7149d905428b-provider_extension_uses_the_same_validated_manual_merge"></a>
### `provider_extension_uses_the_same_validated_manual_merge`

<storycode:copy id="f-7149d905428b-provider_extension_uses_the_same_validated_manual_merge">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn provider_extension_uses_the_same_validated_manual_merge() {
    let discovered =
        launch_profiles::discover_with(&ProjectTree::default(), &[&ExampleProvider]).unwrap();
    assert_eq!(discovered[0].definition.command, ["tool", "test"]);
    let configured = tree(&[(
        ".hick-launch.json",
        r#"{"version":1,"profiles":[{"id":"custom","name":"Manual target","command":["other"]}]}"#,
    )]);
    let merged = launch_profiles::discover_with(&configured, &[&ExampleProvider]).unwrap();
    assert_eq!(merged.len(), 1);
    assert_eq!(merged[0].definition.name, "Manual target");
    assert_eq!(merged[0].definition.command, ["other"]);
}
</storycode:copy>
<a id="f-7149d905428b-launch_selection_is_frozen_to_the_listed_project"></a>
### `launch_selection_is_frozen_to_the_listed_project`

<storycode:copy id="f-7149d905428b-launch_selection_is_frozen_to_the_listed_project">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn launch_selection_is_frozen_to_the_listed_project() {
    let temp = tempfile::tempdir().unwrap();
    std::fs::write(temp.path().join("app.py"), "print(1)\n").unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    let context = registry
        .launch_context(temp.path(), "hick:///app.py", "new", None)
        .unwrap();
    let selection = hickory_cli::debug_sessions::ProfileSelection {
        id: "app:app.py".into(),
        fingerprint: context.fingerprint(),
        attach_process: None,
    };
    assert_eq!(
        context.selected(&selection).unwrap().definition.name,
        "app.py"
    );
    let transient = hickory_cli::debug_sessions::ProfileSelection {
        id: launch_profiles::TRANSIENT_ATTACH_ID.into(),
        fingerprint: context.fingerprint(),
        attach_process: Some(launch_profiles::AttachProcess {
            pid: std::num::NonZeroU32::new(12345).unwrap(),
            language: "csharp".into(),
            start_time: None,
        }),
    };
    let attach = context.selected(&transient).unwrap();
    assert!(attach.can_debug);
    assert_eq!(attach.definition.name, "Attach to PID 12345");
    assert!(attach.run_argv(temp.path()).is_err());
    assert!(context.profiles().unwrap().iter().all(|p| p.definition.id != transient.id));
    std::fs::write(temp.path().join("app.py"), "print(2)\n").unwrap();
    let changed = registry
        .launch_context(temp.path(), "hick:///app.py", "new", None)
        .unwrap();
    assert!(changed.selected(&transient).is_err());
    assert!(
        changed
            .selected(&selection)
            .unwrap_err()
            .to_string()
            .contains("project changed")
    );
}

#[tokio::test]
#[ignore = "requires a .NET 10 SDK and netcoredbg on PATH"]
async fn managed_profiles_honor_entry_stop_and_just_my_code() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path();
    std::fs::write(root.join("Program.cs"),
        "int answer = Dependency.Helper.GetValue();\nSystem.Console.WriteLine(answer);\n").unwrap();
    std::fs::create_dir(root.join("Dependency")).unwrap();
    std::fs::write(root.join("Dependency/Library.csproj"),
        r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();
    std::fs::write(root.join("Dependency/Helper.cs"), r#"
namespace Dependency;
public static class Helper {
    [System.Diagnostics.DebuggerNonUserCode]
    public static int GetValue() {
        int answer = 42;
        return answer;
    }
}
"#).unwrap();
    std::fs::write(root.join("App.csproj"), r#"<Project Sdk="Microsoft.NET.Sdk">
        <PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework></PropertyGroup>
        <ItemGroup><Compile Remove="Dependency/**/*.cs"/><ProjectReference Include="Dependency/Library.csproj"/></ItemGroup>
        </Project>"#).unwrap();
    std::fs::write(root.join(launch_profiles::CONFIG), r#"{"version":1,"profiles":[
        {"id":"all-code","name":"Debug dependency","program":"Program.cs","artifact":"bin/Debug/net10.0/App.dll",
         "debug":{"just_my_code":false,"stop_at_entry":true}},
        {"id":"user-code","name":"Debug user code","program":"Program.cs","artifact":"bin/Debug/net10.0/App.dll",
         "debug":{"just_my_code":true,"stop_at_entry":true}}
    ]}"#).unwrap();
    let build = tokio::process::Command::new("dotnet").args(["build", "--nologo"])
        .current_dir(root).output().await.unwrap();
    assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stdout));
    let registry = hickory_cli::debug_sessions::Registry::new();
    for (profile, expect_dependency) in [("all-code", true), ("user-code", false)] {
        let context = registry.launch_context(root, "hick:///Program.cs", "new", None).unwrap();
        let selection = hickory_cli::debug_sessions::ProfileSelection {
            id: profile.into(), fingerprint: context.fingerprint(), attach_process: None,
        };
        let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {}).await.unwrap();
        assert!(statuses.is_empty());
        let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(stopped.reason, "entry");
        live.session.step(hick_dap::Step::In, stopped.thread_id, None).await.unwrap();
        let stepped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        let stack = live.session.stack(stepped.thread_id).await.unwrap();
        assert_eq!(stack[0].name.contains("Dependency.Helper.GetValue"), expect_dependency, "{profile}: {stack:?}");
        registry.reap(&id).await;
    }
}

#[cfg(unix)]
#[tokio::test]
#[ignore = "requires Node with js-debug and Python with debugpy"]
async fn script_profiles_pause_before_the_first_statement() {
    let registry = hickory_cli::debug_sessions::Registry::new();
    for (name, source) in [
        ("app.js", "require('node:fs').writeFileSync('entered', 'yes');\n"),
        ("app.py", "with open('entered', 'w') as output: output.write('yes')\n"),
    ] {
        let directory = tempfile::tempdir().unwrap();
        let root = directory.path();
        if let Some(cache) = std::env::var_os("HICKORY_TEST_ADAPTER_CACHE") {
            std::os::unix::fs::symlink(cache, root.join(".hick-cache")).unwrap();
        }
        std::fs::write(root.join(name), source).unwrap();
        let profile = serde_json::json!({"version": 1, "profiles": [{
            "id": "entry", "name": "Debug at entry", "program": name, "debug": { "stop_at_entry": true },
        }]});
        std::fs::write(root.join(launch_profiles::CONFIG), profile.to_string()).unwrap();
        let context = registry.launch_context(root, &format!("hick:///{name}"), "new", None).unwrap();
        let selection = hickory_cli::debug_sessions::ProfileSelection {
            id: "entry".into(), fingerprint: context.fingerprint(), attach_process: None,
        };
        let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {})
            .await.unwrap_or_else(|error| panic!("{name}: {error:#}"));
        assert!(statuses.is_empty(), "{name}");
        let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap()
            .unwrap_or_else(|| panic!("{name} did not stop at entry"));
        let frames = live.session.stack(stopped.thread_id).await.unwrap();
        assert!(frames.iter().any(|frame| frame.in_document && frame.line == Some(0)), "{name}: {frames:?}");
        assert!(!root.join("entered").exists(), "{name} ran before the entry stop");
        live.session.step(hick_dap::Step::Continue, stopped.thread_id, None).await.unwrap();
        let stopped_again = tokio::time::timeout(std::time::Duration::from_secs(15), live.session.wait_until_stop())
            .await.unwrap_or_else(|_| panic!("{name} did not finish")).unwrap();
        assert!(stopped_again.is_none(), "{name}");
        assert_eq!(std::fs::read_to_string(root.join("entered")).unwrap(), "yes", "{name}");
        registry.reap(&id).await;
    }
}

#[cfg(unix)]
#[tokio::test]
#[ignore = "requires Go and Delve"]
async fn go_profile_pauses_at_process_entry() {
    let directory = tempfile::tempdir().unwrap();
    let root = directory.path();
    if let Some(cache) = std::env::var_os("HICKORY_TEST_ADAPTER_CACHE") {
        std::os::unix::fs::symlink(cache, root.join(".hick-cache")).unwrap();
    }
    std::fs::write(root.join("go.mod"), "module example.com/entry\n\ngo 1.24\n").unwrap();
    std::fs::write(root.join("main.go"), r#"package main
import "os"
func main() {
    if err := os.WriteFile("entered", []byte("yes"), 0600); err != nil { panic(err) }
}
"#).unwrap();
    std::fs::write(root.join(launch_profiles::CONFIG), r#"{"version":1,"profiles":[{
        "id":"entry","name":"Debug at entry","program":"main.go","debug":{"stop_at_entry":true}
    }]}"#).unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    let context = registry.launch_context(root, "hick:///main.go", "new", None).unwrap();
    let selection = hickory_cli::debug_sessions::ProfileSelection {
        id: "entry".into(), fingerprint: context.fingerprint(), attach_process: None,
    };
    let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {}).await.unwrap();
    assert!(statuses.is_empty());
    let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap().unwrap();
    assert_eq!(stopped.reason, "entry");
    assert!(!root.join("entered").exists());
    live.session.step(hick_dap::Step::Continue, stopped.thread_id, None).await.unwrap();
    assert!(tokio::time::timeout(std::time::Duration::from_secs(15), live.session.wait_until_stop())
        .await.unwrap().unwrap().is_none());
    assert_eq!(std::fs::read_to_string(root.join("entered")).unwrap(), "yes");
    registry.reap(&id).await;
}

#[tokio::test]
#[ignore = "requires Python with debugpy"]
async fn python_profiles_honor_just_my_code_when_stepping_into_the_standard_library() {
    let directory = tempfile::tempdir().unwrap();
    let root = directory.path();
    std::fs::write(root.join("app.py"), "import json\nvalue = json.loads('42')\nprint(value)\n").unwrap();
    std::fs::write(root.join(launch_profiles::CONFIG), r#"{"version":1,"profiles":[
        {"id":"all-code","name":"Debug dependency","program":"app.py","debug":{"just_my_code":false,"stop_at_entry":true}},
        {"id":"user-code","name":"Debug user code","program":"app.py","debug":{"just_my_code":true,"stop_at_entry":true}}
    ]}"#).unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    for (profile, expect_dependency) in [("all-code", true), ("user-code", false)] {
        let context = registry.launch_context(root, "hick:///app.py", "new", None).unwrap();
        let selection = hickory_cli::debug_sessions::ProfileSelection {
            id: profile.into(), fingerprint: context.fingerprint(), attach_process: None,
        };
        let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {}).await.unwrap();
        assert!(statuses.is_empty());
        let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(stopped.reason, "entry");
        live.session.step(hick_dap::Step::Over, stopped.thread_id, None).await.unwrap();
        let at_call = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        live.session.step(hick_dap::Step::In, at_call.thread_id, None).await.unwrap();
        let stepped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        let stack = live.session.stack(stepped.thread_id).await.unwrap();
        assert_eq!(stack[0].name == "loads", expect_dependency, "{profile}: {stack:?}");
        registry.reap(&id).await;
    }
}

#[cfg(target_os = "linux")]
#[tokio::test]
async fn process_attach_refuses_stale_discovery_before_starting_an_adapter() {
    let temp = tempfile::tempdir().unwrap();
    std::fs::write(temp.path().join("app.py"), "print(1)\n").unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    let context = registry.launch_context(temp.path(), "hick:///app.py", "new", None).unwrap();
    let selection = hickory_cli::debug_sessions::ProfileSelection {
        id: launch_profiles::TRANSIENT_ATTACH_ID.into(),
        fingerprint: context.fingerprint(),
        attach_process: Some(launch_profiles::AttachProcess {
            pid: std::num::NonZeroU32::new(std::process::id()).unwrap(),
            language: "csharp".into(),
            start_time: Some("expired".into()),
        }),
    };
    let mut output = Vec::new();
    let result = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |line| output.push(line)).await;
    assert!(matches!(result, Err(error) if error.to_string().contains("Refresh the list")));
    assert!(output.is_empty());
}
</storycode:copy>

### Assemble `crates/hickory-cli/tests/launch_profiles.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/tests/launch_profiles.rs"><storycode:paste select="#f-7149d905428b-tree"/><storycode:paste select="#f-7149d905428b-library_discovery_selects_the_calling_application_without_running_project_code"/><storycode:paste select="#f-7149d905428b-manual_profiles_share_discovery_override_by_id_and_keep_argument_boundaries"/><storycode:paste select="#f-7149d905428b-ambiguous_targets_require_a_choice_and_unknown_configuration_is_not_silently_ignored"/><storycode:paste select="#f-7149d905428b-manifest_scripts_and_test_definitions_become_run_only_targets"/><storycode:paste select="#f-7149d905428b-ExampleProvider"/><storycode:paste select="#f-7149d905428b-impl-Provider-for-ExampleProvider"/><storycode:paste select="#f-7149d905428b-provider_extension_uses_the_same_validated_manual_merge"/><storycode:paste select="#f-7149d905428b-launch_selection_is_frozen_to_the_listed_project"/></storycode:file>

## Implementation review

### Implementation

- [apps/web/src/debug/breakpointPreferences.ts](../../../mechanisms/apps/web/src/debug/breakpointPreferences.ts.md#output-9ef53203ebd0)
- [apps/web/src/debug/launchProfiles.tsx](../../../mechanisms/apps/web/src/debug/launchProfiles.tsx.md#output-1a7a9a03aa8d)
- [apps/web/src/debug/plainDebugHosts.tsx](contract.md#output-238f66c701b0)
- [apps/web/src/debug/projectDebugSurface.tsx](contract.md#output-75fab5522700)
- [apps/web/src/editor/generated/hick-lang/hick_lang_bg.wasm](../../../shared/files/apps/web/src/editor/generated/hick-lang/hick_lang_bg.wasm.md)
- [crates/hick-lang/src/project/evaluate.rs](../../../mechanisms/crates/hick-lang/src/project/evaluate.rs.md#output-4957ad4b2f9a)
- [crates/hick-debug/src/debug_profiles.rs](contract.md#output-05e2104e1cc1)
- [crates/hick-debug/src/launch_profiles.rs](contract.md#output-01e001976095)
- [crates/hickory-cli/src/serve/launch_profiles.rs](contract.md#output-97a426cc0869)

### Tests and fixtures

- apps/web/e2e/literate-editor.spec.ts
- [apps/web/src/debug/launchProfiles.test.tsx](../../../mechanisms/apps/web/src/debug/launchProfiles.tsx.md#output-af7d3cd605b8)
- [apps/web/src/debug/plainDebugHosts.test.tsx](contract.md#output-3b3668793103)
- [apps/web/src/debug/projectDebugSurface.test.tsx](../../../mechanisms/apps/web/src/debug/projectDebugSurface.test.tsx.md#output-777a3021cd65)
- [crates/hick-lang/tests/project_debug.rs](../../../mechanisms/crates/hick-lang/tests/project_debug.rs.md#output-3d2aa0516f40)
- [crates/hickory-cli/tests/launch_profiles.rs](contract.md#output-7149d905428b)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.

## Exercise an owned external debugpy target

The fixture starts its own debugpy endpoint, then chooses its default attach
profile through the existing source Debug gesture. Watch and Step use the real
provider. Stop must leave that independently launched target running; only the
fixture's explicit finish marker lets it exit. Retained source, editor state and
native undo remain separate from runtime source authority. This browser witness
does not establish native physical-input or other-adapter acceptance.

<storycode:copy id="debug-endpoint-attach-browser-witness">
#!/usr/bin/env python3
"""Owned debugpy endpoint attach through the existing browser Debug gesture."""
import argparse, importlib.util, json, os, signal, socket, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sys_exit(code):
 raise SystemExit(code)
def wait(check,message):
 deadline=time.monotonic()+30
 while time.monotonic()<deadline:
  value=check()
  if value:return value
  time.sleep(.03)
 raise AssertionError(message)
def port():
 with socket.socket() as reservation:
  reservation.bind(('127.0.0.1',0));return reservation.getsockname()[1]
def main():
 signal.signal(signal.SIGTERM,lambda signum,_frame:sys_exit(128+signum))
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('--serve-only',action='store_true')
 parser.add_argument('--engine',type=Path,default=ROOT/'target/source-edit-focus/debug/examples/engine_client')
 parser.add_argument('--venv',type=Path,default=ROOT/'target/thread-debug-env')
 args=parser.parse_args();python=args.venv.resolve()/'bin/python'
 if not python.is_file():parser.error('Provide the prepared debugpy environment with --venv')
 spec=importlib.util.spec_from_file_location('fixture',ROOT/'scripts/test-simple-browser.py')
 fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
 processes=[];driver=None
 with tempfile.TemporaryDirectory(prefix='hickory-debug-attach-') as folder:
  temporary=Path(folder);root=temporary/'workspace';root.mkdir();(root/'.git').mkdir()
  endpoint=port();ready=temporary/'target-ready';finish=temporary/'finish-target'
  source=('import debugpy, time\nfrom pathlib import Path\nvalue = 41\n'
   f'debugpy.listen(("127.0.0.1", {endpoint}))\n'
   f'Path({str(ready)!r}).write_text("ready")\n'
   'debugpy.wait_for_client()\ndebugpy.breakpoint()\n'
   f'while not Path({str(finish)!r}).exists():\n    time.sleep(0.02)\n')
  (root/'main.py').write_text(source)
  (root/'.hick-launch.json').write_text(json.dumps({'version':1,'profiles':[{'id':'external','name':'Owned external Python','attach':{'port':endpoint,'arguments':{'justMyCode':False}},'default':True}]}))
  environment={**os.environ,'HICKORY_STATE_DIR':str(temporary/'state')}
  try:
   target=fixture.start([str(python),str(root/'main.py')],cwd=root);processes.append(target)
   wait(lambda:ready.exists(),'Owned external debugpy endpoint did not become ready')
   web_port=port()
   server=fixture.start([str(args.engine.resolve()),str(root),'window',f'http://127.0.0.1:{web_port}'],env=environment);processes.append(server)
   origin=fixture.origin(server)
   if args.serve_only:
    print(json.dumps({'origin':origin,'workspace':str(root),'input':'main.py','endpoint':endpoint,'target_pid':target.pid,'provider':'owned debugpy endpoint','acceptance':'not run'}),flush=True)
    while True:time.sleep(1)
   vite=fixture.start(['node','node_modules/vite/bin/vite.js','--config','vite.simple.config.ts','--host','127.0.0.1','--port',str(web_port),'--strictPort'],cwd=ROOT/'apps/web',env={**environment,'HICKORY_API_ORIGIN':origin});processes.append(vite)
   driver=fixture.BrowserDriver(fixture.origin(vite)+'/simple.html')
   driver.act('open',path='main.py');driver.act('remember-editor',path='main.py')
   size=driver.act('editor-size',path='main.py');driver.act('debug-start',path='main.py')
   wait(lambda:any('paused' in status.lower() for status in driver.act('debug-state')),'Existing Debug gesture did not attach and pause')
   assert target.poll() is None
   driver.act('source-tests-edit',path='main.py',text='\n# retained unsaved attach draft\n')
   selection=driver.act('construction-source',path='main.py',selection=True)
   assert driver.act('debug-watch',expression='value')=='41'
   driver.act('debug-step')
   wait(lambda:any('paused' in status.lower() for status in driver.act('debug-state')),'Attached process did not step')
   assert driver.act('editor-is-retained',path='main.py') and driver.act('editor-size',path='main.py')==size
   assert driver.act('construction-source',path='main.py',selection=True)==selection
   driver.act('debug-stop');time.sleep(.15)
   assert target.poll() is None,'Disconnect terminated an externally owned target'
   assert (root/'main.py').read_text()==source
   assert not driver.act('debug-diagnostics')['errors']
   driver.act('undo',path='main.py');assert driver.act('construction-source',path='main.py')==source
   finish.write_text('Allow only this owned fixture target to finish')
   target.wait(timeout=15);assert target.returncode==0
   print('PASS real debugpy endpoint/browser: existing Debug profile, attach/pause/watch/step, detach leaves external target running, retained editor/selection/geometry/undo/unsaved text and unchanged source disk',flush=True)
  except Exception:
   if driver:
    print('Attach diagnostics:',json.dumps(driver.act('debug-diagnostics'),ensure_ascii=False),flush=True)
    print('Attach wire:',json.dumps(driver.act('debug-wire')),flush=True)
   raise
  finally:
   if driver:driver.close()
   for process in reversed(processes):fixture.stop(process)
if __name__=='__main__':main()
</storycode:copy>
<storycode:file path="scripts/test-debug-attach.py"><storycode:paste select="#debug-endpoint-attach-browser-witness"/></storycode:file>

</storycode:doc>
