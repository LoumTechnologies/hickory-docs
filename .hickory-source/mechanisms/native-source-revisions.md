<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Use exact bytes for native source revisions

For maintainers changing workspace services independently of the editor renderer.

Swift linguistic equality treats composed and decomposed Unicode forms as equal, but their UTF-8 bytes and UTF-16 offsets can differ. Source identity must preserve those differences. The witnesses require normalization-only edits to remain dirty and observable, retire older test observations, preserve real normalization proposals, reject superseded proposals and publish new language-snapshot bytes. They instantiate this product's own models; no language provider is simulated or started.

Use one explicit byte comparator at source admission, stale-response checks and source-derived cache keys. Shared contiguous storage can return immediately. For independent storage, compare contiguous bytes with the platform memory comparator. TextKit can supply an Objective-C-backed string during a viewport refresh. Make that local value contiguous once so comparison can read a buffer without calling back into TextKit for each byte. An exact-text value supplies byte-based Equatable semantics to Observation and SwiftUI change detection without replacing the String API used by editor renderers. Source maps compare UTF-8 path keys and exact values. Callers still require a captured source for positional authority.

Large drafts from the Rust editor retain their immutable snapshot. Compare
them to the saved baseline or another draft without assembling the rope.
When a consumer needs the full String, cache it on that snapshot so a
background parser and a later Save can share the read.
Mount and synchronize the Rust view from that snapshot. Metadata consumers
can inspect the editor identity, selection or attachment without asking
the retained source to assemble a String.

<ui:copy id="native-exact-source-identity">
import Foundation
#if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
import HickoryRustEditor

private final class RetainedSourceText: @unchecked Sendable {
    let snapshot: RustEditorSnapshot
    private let lock = NSLock()
    private var cached: String?

    init(_ snapshot: RustEditorSnapshot) { self.snapshot = snapshot }

    var hasMaterialized: Bool { lock.withLock { cached != nil } }

    func read() -> String {
        lock.withLock {
            if let cached { return cached }
            guard let text = snapshot.string(in: 0..<snapshot.length) else {
                preconditionFailure("A complete, retained editor snapshot must be readable.")
            }
            cached = text
            return text
        }
    }
}
#endif
/** Linguistic equivalence cannot establish a code or protocol-byte revision. */
func exactUTF8(_ lhs: String?, _ rhs: String?) -> Bool {
    guard var lhs, var rhs else { return lhs == nil && rhs == nil }
    return lhs.withUTF8 { left in
        rhs.withUTF8 { right in
            guard left.count == right.count else { return false }
            if left.isEmpty || left.baseAddress == right.baseAddress { return true }
            guard let a = left.baseAddress, let b = right.baseAddress else { return false }
            return memcmp(a, b, left.count) == 0
        }
    }
}
/** Observation must publish byte-distinct text even when String equality says equal. */
struct ExactSourceText:Equatable,Sendable {
    private let stored: String
    #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
    private let retained: RetainedSourceText?

    init(_ snapshot: RustEditorSnapshot) {
        stored = ""
        retained = RetainedSourceText(snapshot)
    }
    #endif

    init(_ text: String) {
        stored = text
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        retained = nil
        #endif
    }

    var text: String {
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        if let retained { return retained.read() }
        #endif
        return stored
    }

    var isRetained: Bool {
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        return retained != nil
        #else
        return false
        #endif
    }

    #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
    var hasMaterializedText: Bool { retained?.hasMaterialized ?? true }
    var retainedSnapshot: RustEditorSnapshot? { retained?.snapshot }
    #endif

    func matches(_ text: String) -> Bool {
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        if let retained { return retained.snapshot.matchesText(text) }
        #endif
        return exactUTF8(stored, text)
    }

    static func ==(lhs: Self, rhs: Self) -> Bool {
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        if let left = lhs.retained, let right = rhs.retained {
            return left.snapshot.hasSameText(as: right.snapshot)
        }
        if let right = rhs.retained { return right.snapshot.matchesText(lhs.stored) }
        #endif
        return lhs.matches(rhs.stored)
    }
}
func exactSourceValues(_ values:[String:String])->[Data:ExactSourceText] {
    Dictionary(uniqueKeysWithValues:values.map {(Data($0.key.utf8),ExactSourceText($0.value))})
}
</ui:copy>

<ui:copy id="native-source-revision-witness">
import XCTest
import Observation
#if os(macOS)
import AppKit
#endif
@testable import HickorySimple
@MainActor final class SourceRevisionTests:XCTestCase {
    let before="let value = \"\u{e9}\"\n"
    let after="let value = \"e\u{301}\"\n"
    func buffer(_ text:String)->DocumentBuffer {DocumentBuffer(file:FileNode(name:"source.txt",path:"source.txt",dir:false),text:FileText(path:"source.txt",content:text,hash:nativeSourceHash(text)))}
    func testNormalizationOnlyEditIsDirtyAndPublishesARevision() async {
        XCTAssertEqual(before,after,"Swift's linguistic equality must not establish source identity")
        let value=buffer(before),changed=expectation(description:"byte-distinct source revision")
        withObservationTracking({_ = value.text},onChange:{changed.fulfill()})
        value.text=after
        XCTAssertNotEqual(nativeSourceHash(before),nativeSourceHash(after));XCTAssertTrue(value.text.utf8.elementsEqual(after.utf8));XCTAssertTrue(value.dirty)
        await fulfillment(of:[changed],timeout:0.2)
        value.base=after;XCTAssertFalse(value.dirty)
    }
    func testEqualLengthCanonicalFormsStillHaveDifferentRevisions() {
        let a="a\u{315}\u{300}",b="a\u{300}\u{315}"
        XCTAssertEqual(a,b);XCTAssertEqual(a.utf8.count,b.utf8.count)
        XCTAssertFalse(exactUTF8(a,b));XCTAssertNotEqual(ExactSourceText(a),ExactSourceText(b))
    }
    #if os(macOS)
    func testTextKitSourceComparisonPreservesExactBytesNearEOF() {
        let prefix = String(repeating: "let value = \"🦔\"\r\n", count: 8192)
        let original = prefix + "a\u{315}\u{300}"
        let reordered = prefix + "a\u{300}\u{315}"
        let storage = NSTextStorage(string: original)
        XCTAssertEqual(storage.string, reordered)
        XCTAssertTrue(exactUTF8(storage.string, original))
        XCTAssertFalse(exactUTF8(storage.string, reordered))
    }
    #endif
    func testTestObservationRejectsDifferentSourceBytes() {
        let a=TestSourceSnapshot(workspace:"root",request:TestSourceRequest(path:"source.txt",source:before,projectEntry:nil))
        let b=TestSourceSnapshot(workspace:"root",request:TestSourceRequest(path:"source.txt",source:after,projectEntry:nil))
        let facts=SourceTestScan(version:1,input_path:"source.txt",fingerprint:"scan",source_hashes:["source.txt":nativeSourceHash(before)],candidates:[],scope:"plain",syntax_complete:true,notices:[],unsupported_languages:[],unclassified_outputs:[],unused_sources:[])
        XCTAssertFalse(testSourceCurrent(a,facts,b));XCTAssertNotEqual(a,b)
        var contributorA=a,contributorB=a,projectFacts=facts
        contributorA.request.sources["helper.md"]=before;contributorB.request.sources["helper.md"]=after
        projectFacts.source_hashes["helper.md"]=nativeSourceHash(before)
        XCTAssertFalse(testSourceCurrent(contributorA,projectFacts,contributorB))
    }
    func testNormalizationProposalAndStaleGuardUseSourceBytes()throws {
        let source="\u{e9}",replacement="e\u{301}"
        let edit:[String:Any]=["changes":[languageURI("source.txt"):[["range":["start":["line":0,"character":0],"end":["line":0,"character":1]],"newText":replacement]]]]
        let plan=try planWorkspaceEdit("Normalize source",raw:edit,sources:["source.txt":SourceSnapshot(text:source,writable:true)])
        XCTAssertTrue(try XCTUnwrap(plan.patches.first).after.utf8.elementsEqual(replacement.utf8))
        XCTAssertNotNil(validateChangePlan(plan,sources:["source.txt":SourceSnapshot(text:replacement,writable:true)]))
        XCTAssertNotEqual(SourceReplacement(from:0,to:1,text:source),SourceReplacement(from:0,to:1,text:replacement))
    }
    func testLanguageSnapshotPublishesCanonicalEquivalentBytes() async throws {
        let value=buffer(before),engine=try Engine(address:"http://127.0.0.1:1"),language=NativeLanguage(engine:engine,buffer:value)
        language.diagnosticSource=before
        let changed=expectation(description:"new diagnostic source bytes")
        withObservationTracking({_ = language.diagnosticSource},onChange:{changed.fulfill()})
        language.diagnosticSource=after
        await fulfillment(of:[changed],timeout:0.2)
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Tests/SourceRevisionTests.swift"><ui:paste select="#native-source-revision-witness"/></ui:file>
<ui:file path="apps/apple-simple/Sources/SourceRevision.swift"><ui:paste select="#native-exact-source-identity"/></ui:file>
</ui:doc>
