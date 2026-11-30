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
