<collab:doc xmlns:collab="http://www.hickorydocs.com/1.0">
# Keep concurrent editor sessions on one source

For maintainers adding collaboration to an editor host. Enable the
`collaboration` Cargo feature to pair the local rope with a Yrs replica.
Hosts can continue to use the same immutable snapshots for rendering and
background analysis. The default buffer keeps its existing dependency
set and foreground editing path.

## Start each actor from shared history

The shared text is named `source`. Use UTF-16 indices to match the existing
Hickory collaboration rooms and Yjs. Seed a document by editing one empty
replica, then synchronize the others from its update. Starting each replica
with its own insertion would duplicate the text after synchronization.

<collab:copy id="editor-collaboration-replica">
use crate::{Buffer, Change, EditError, Snapshot};
use std::{
    ops::Range,
    sync::{
        Arc, Mutex,
        atomic::{AtomicU64, Ordering},
    },
};
use yrs::undo::{Options as UndoOptions, UndoManager};
use yrs::{
    Any, Assoc, Doc, OffsetKind, Options, Out, ReadTxn, StateVector, StickyIndex, Subscription,
    Text, TextRef, Transact, Update,
    branch::{Branch, BranchPtr},
    types::{Delta, Observable},
    updates::{decoder::Decode, encoder::Encode},
};

const LOCAL_ORIGIN: &str = "hick-editor-local";

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum CollaborationError {
    Edit(EditError),
    InvalidStateVector,
    InvalidAnchor,
    InvalidUpdate,
    IncompatibleSource,
    NeedsResync,
}

pub struct LocalEdit {
    pub change: Change,
    /// Yjs update v1. An empty vector means the operation made no change.
    pub update: Vec<u8>,
}

/// One actor's document. The rope provides immutable editor snapshots and
/// Yrs provides causal history. The foreground buffer remains readable if an
/// incompatible update invalidates the collaborative session.
pub struct Collaboration {
    _listener: Subscription,
    history: Option<UndoManager<Arc<AtomicU64>>>,
    history_tokens: Arc<HistoryTokens>,
    buffer: Buffer,
    doc: Doc,
    text: TextRef,
    incoming: Arc<Mutex<Vec<Delta>>>,
    needs_resync: bool,
}

impl Default for Collaboration {
    fn default() -> Self {
        Self::new()
    }
}

impl Collaboration {
    /// Starts an empty replica. Seed a shared document once, then deliver that
    /// actor's update to new replicas. Independent seeds are separate edits.
    pub fn new() -> Self {
        Self::with_options(Options::default())
    }

    /// The browser supplies an actor ID from its host entropy source.
    pub fn with_client_id(client_id: u32) -> Self {
        // The update v1 decoder reads actor IDs as 32-bit integers.
        Self::with_options(Options::with_client_id(u64::from(client_id)))
    }

    fn with_options(mut options: Options) -> Self {
        options.offset_kind = OffsetKind::Utf16;
        let doc = Doc::with_options(options);
        let text = doc.get_or_insert_text("source");
        let incoming = Arc::new(Mutex::new(Vec::new()));
        let listener = text.observe({
            let incoming = Arc::clone(&incoming);
            let local_origin = yrs::Origin::from(LOCAL_ORIGIN);
            move |txn, event| {
                if txn.origin() != Some(&local_origin) {
                    *incoming.lock().unwrap() = event.delta(txn).to_vec();
                }
            }
        });
        Self {
            buffer: Buffer::new(""),
            doc,
            text,
            incoming,
            _listener: listener,
            history: None,
            history_tokens: Arc::new(HistoryTokens::default()),
            needs_resync: false,
        }
    }

    pub fn snapshot(&self) -> Snapshot {
        self.buffer.snapshot()
    }

    fn require_synced(&self) -> Result<(), CollaborationError> {
        if self.needs_resync {
            Err(CollaborationError::NeedsResync)
        } else {
            Ok(())
        }
    }

    /// Encode the integrated history summary for another replica.
    pub fn state_vector(&self) -> Result<Vec<u8>, CollaborationError> {
        self.require_synced()?;
        Ok(self.doc.transact().state_vector().encode_v1())
    }

    /// Encode an update for a peer's state vector. An empty byte slice requests
    /// the integrated history for an empty peer.
    pub fn update_since(&self, state_vector: &[u8]) -> Result<Vec<u8>, CollaborationError> {
        self.require_synced()?;
        let vector = if state_vector.is_empty() {
            StateVector::default()
        } else {
            StateVector::decode_v1(state_vector)
                .map_err(|_| CollaborationError::InvalidStateVector)?
        };
        Ok(self.doc.transact().encode_diff_v1(&vector))
    }

    /// Verify history against a server reply to an empty state vector.
    /// Clocks alone cannot confirm a delete-only edit.
    pub fn history_confirmed_by(&self, full_update: &[u8]) -> Result<bool, CollaborationError> {
        self.require_synced()?;
        let remote = Update::decode_v1(full_update).map_err(|_| CollaborationError::InvalidUpdate)?;
        let remote_doc = Doc::new();
        remote_doc
            .transact_mut()
            .apply_update(remote)
            .map_err(|_| CollaborationError::InvalidUpdate)?;
        let remote_txn = remote_doc.transact();
        if remote_txn.store().pending_update().is_some() || remote_txn.store().pending_ds().is_some() {
            return Ok(false);
        }
        let txn = self.doc.transact();
        let local_vector = txn.state_vector();
        let remote_vector = remote_txn.state_vector();
        if local_vector
            .iter()
            .any(|(client, time)| remote_vector.get(client) < *time)
        {
            return Ok(false);
        }
        let local_deletes = Update::decode_v1(&txn.encode_diff_v1(&local_vector))
            .map_err(|_| CollaborationError::InvalidUpdate)?;
        let remote_deletes = Update::decode_v1(&remote_txn.encode_diff_v1(&remote_vector))
            .map_err(|_| CollaborationError::InvalidUpdate)?;
        let mut remote_deletes = remote_deletes.delete_set().clone();
        remote_deletes.squash();
        let mut combined = remote_deletes.clone();
        combined.merge(local_deletes.delete_set().clone());
        combined.squash();
        Ok(combined == remote_deletes)
    }

</collab:copy>

## Return a wire update for a local edit

Validate the exact rendered revision and both scalar boundaries before writing
to Yrs. Its position type is narrower than the rope's, so check the size
before converting. The host can queue the returned update for transport while
it paints from its next snapshot. The local-origin tag skips the observer
because the rope already has the edit.

For grouped commands, validate every range against the same snapshot before
writing either model. Apply the edits from right to left so the untouched ranges
keep their original offsets. Check the intermediate Yrs text lengths in that
same order. The host receives one wire update and peers see the group together.

<collab:copy id="editor-collaboration-local">
    /// Replace a source byte range and emit the corresponding Yjs transaction.
    pub fn replace(
        &mut self,
        base: &Snapshot,
        bytes: Range<usize>,
        replacement: &str,
    ) -> Result<LocalEdit, CollaborationError> {
        self.replace_in_history_group(base, bytes, replacement, false)
    }

    /// Publish a local edit immediately and optionally join the preceding undo step.
    pub fn replace_in_history_group(
        &mut self,
        base: &Snapshot,
        bytes: Range<usize>,
        replacement: &str,
        join_previous: bool,
    ) -> Result<LocalEdit, CollaborationError> {
        self.require_synced()?;
        let invalid = CollaborationError::Edit(EditError::InvalidRange);
        if !self.buffer.is_current(base) {
            return Err(CollaborationError::Edit(EditError::StaleSnapshot));
        }
        let start = base.byte_to_utf16(bytes.start).ok_or(invalid)?;
        let end = base.byte_to_utf16(bytes.end).ok_or(invalid)?;
        let inserted = replacement.encode_utf16().count();
        let length = end.checked_sub(start).ok_or(invalid)?;
        let size = base
            .len_utf16()
            .checked_sub(length)
            .and_then(|size| size.checked_add(inserted))
            .ok_or(invalid)?;
        if size > u32::MAX as usize {
            return Err(invalid);
        }
        let change = self
            .buffer
            .replace(base, bytes, replacement)
            .map_err(CollaborationError::Edit)?;
        let update = if length == 0 && replacement.is_empty() {
            Vec::new()
        } else {
            if !join_previous && let Some(history) = &mut self.history {
                history.reset();
            }
            let mut txn = self.doc.transact_mut_with(LOCAL_ORIGIN);
            if length != 0 {
                self.text
                    .remove_range(&mut txn, start as u32, length as u32);
            }
            if !replacement.is_empty() {
                self.text.insert(&mut txn, start as u32, replacement);
            }
            txn.encode_update_v1()
        };
        Ok(LocalEdit { change, update })
    }

    /// Apply sorted UTF-8 replacements against one revision in one Yrs transaction.
    pub fn replace_many(
        &mut self,
        base: &Snapshot,
        edits: &[(Range<usize>, &str)],
    ) -> Result<Vec<u8>, CollaborationError> {
        self.require_synced()?;
        if !self.buffer.is_current(base) {
            return Err(CollaborationError::Edit(EditError::StaleSnapshot));
        }
        let invalid = CollaborationError::Edit(EditError::InvalidRange);
        let mut through = 0;
        let mut changes = Vec::new();
        for (bytes, replacement) in edits {
            let start = base.byte_to_utf16(bytes.start).ok_or(invalid)?;
            let end = base.byte_to_utf16(bytes.end).ok_or(invalid)?;
            let length = end.checked_sub(start).ok_or(invalid)?;
            if start < through {
                return Err(invalid);
            }
            through = end;
            if length != 0 || !replacement.is_empty() {
                changes.push((start, length, *replacement));
            }
        }
        if changes.is_empty() {
            return Ok(Vec::new());
        }
        let mut size = base.len_utf16();
        for &(_, removed, replacement) in changes.iter().rev() {
            size = size
                .checked_sub(removed)
                .and_then(|size| size.checked_add(replacement.encode_utf16().count()))
                .filter(|size| *size <= u32::MAX as usize)
                .ok_or(invalid)?;
        }
        self.buffer
            .replace_many(base, edits.iter().map(|(range, text)| (range.clone(), *text)))
            .map_err(CollaborationError::Edit)?;
        if let Some(history) = &mut self.history {
            history.reset();
        }
        let mut txn = self.doc.transact_mut_with(LOCAL_ORIGIN);
        for (start, removed, replacement) in changes.into_iter().rev() {
            if removed != 0 {
                self.text.remove_range(&mut txn, start as u32, removed as u32);
            }
            if !replacement.is_empty() {
                self.text.insert(&mut txn, start as u32, replacement);
            }
        }
        Ok(txn.encode_update_v1())
    }

</collab:copy>

## Merge remote work without flattening the file

Integrate the wire update, then apply Yrs' observed operations to a temporary
rope that shares the current revision. Yrs can hold an out-of-order update
until a missing predecessor arrives. Publishing the completed rope at once
keeps the prior view available if a translation fails. If integration changed
Yrs but the rope cannot represent the resulting source, hold the last readable
revision and require a fresh replica from trusted history. A decoding failure
leaves both engines available because it happens before the transaction.

An opted-in native host can join successive local transactions into one undo
step while still sending each edit to the room immediately. The host decides
where a group ends. Standalone and batch replacements start a new step. The
manager tracks the local origin, leaving the room seed and peer updates
outside the local history. Undo and redo use the same rope publication path
as incoming changes and emit a new update to send to the other actors.
The fixed clock makes the host's group boundaries portable on WebAssembly,
where Yrs requires the caller to supply a clock.

<collab:copy id="editor-collaboration-merge">
    /// Merge a Yjs update. Returned byte changes are in application order, each
    /// relative to the result of its predecessor. Failed merges leave the last
    /// readable snapshot in place.
    pub fn apply(&mut self, update: &[u8]) -> Result<Vec<Change>, CollaborationError> {
        self.apply_mapped(update, |change, _, _| change)
    }

    // Map each exact replacement while its candidate revision is available.
    // The collected results leave Rust only after the entire merge succeeds.
    pub(crate) fn apply_mapped<T>(
        &mut self,
        update: &[u8],
        map: impl FnMut(Change, Range<usize>, &str) -> T,
    ) -> Result<Vec<T>, CollaborationError> {
        self.require_synced()?;
        if update.is_empty() {
            return Ok(Vec::new());
        }
        let update = Update::decode_v1(update).map_err(|_| CollaborationError::InvalidUpdate)?;
        let integrated = self.doc.transact_mut().apply_update(update);
        if integrated.is_err() {
            self.needs_resync = true;
            return Err(CollaborationError::InvalidUpdate);
        }
        self.publish_observed_change(map)
    }

    fn publish_observed_change<T>(
        &mut self,
        map: impl FnMut(Change, Range<usize>, &str) -> T,
    ) -> Result<Vec<T>, CollaborationError> {
        let delta = std::mem::take(&mut *self.incoming.lock().unwrap());
        let mut candidate = Buffer {
            current: self.buffer.snapshot(),
        };
        let changes = apply_delta(&mut candidate, delta, map);
        let expected = self.text.len(&self.doc.transact()) as usize;
        match changes {
            Some(changes) if candidate.current.len_utf16() == expected => {
                self.buffer = candidate;
                Ok(changes)
            }
            _ => {
                self.needs_resync = true;
                Err(CollaborationError::IncompatibleSource)
            }
        }
    }
}

</collab:copy>

## Identify the history item Yrs actually replays

An editor may attach selection state to a local history action. Counting host
pushes/pops is unsafe: Yrs skips an action whose inserted content a peer has
already deleted. Give each newly added stack item an opaque nonzero token.
Joined transactions keep that item's token; replay reports the item actually
popped. Its newly created inverse receives the same token, so Redo finds the same
selection record. The callbacks share only atomics and one pending inverse
handle; they do not retain the document or manager. Clear the last replay token
before every request, including an empty or refused request. Tokens are private
to one replica and never enter the wire update or authored source.

<collab:copy id="editor-collaboration-history">
#[derive(Default)]
struct HistoryTokens {
    next: AtomicU64,
    replayed: AtomicU64,
    added: Mutex<Option<Arc<AtomicU64>>>,
}

impl Collaboration {
    /// Nonzero identity of the next local undo/redo step, scoped to this replica.
    pub fn history_token(&self, backward: bool) -> u64 {
        self.history
            .as_ref()
            .and_then(|history| {
                if backward {
                    history.undo_stack().last()
                } else {
                    history.redo_stack().last()
                }
            })
            .map_or(0, |item| item.meta.load(Ordering::Relaxed))
    }

    /// The item actually replayed by the last history request; zero if none.
    /// Yrs may skip items already deleted by a peer, so a stack peek is insufficient.
    pub fn replayed_history_token(&self) -> u64 {
        self.history_tokens.replayed.load(Ordering::Relaxed)
    }

    pub fn enable_local_history(&mut self) {
        if self.history.is_none() {
            let options = UndoOptions {
                // A nonzero fixed timestamp makes host boundaries independent
                // of typing speed. Ordinary replacements reset before capture.
                capture_timeout_millis: 1,
                timestamp: Arc::new(|| 1),
                tracked_origins: Default::default(),
                capture_transaction: None,
            };
            let mut history: UndoManager<Arc<AtomicU64>> =
                UndoManager::with_scope_and_options(&self.doc, &self.text, options);
            history.include_origin(LOCAL_ORIGIN);
            history.observe_item_added_with("hickory-history-token", {
                let tokens = Arc::clone(&self.history_tokens);
                move |_, event| {
                    let id = tokens
                        .next
                        .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |value| {
                            value.checked_add(1)
                        })
                        .map_or(0, |value| value + 1);
                    event.meta().store(id, Ordering::Relaxed);
                    *tokens.added.lock().unwrap() = Some(Arc::clone(event.meta()));
                }
            });
            history.observe_item_popped_with("hickory-history-token", {
                let tokens = Arc::clone(&self.history_tokens);
                move |_, event| {
                    let id = event.meta().load(Ordering::Relaxed);
                    tokens.replayed.store(id, Ordering::Relaxed);
                    if let Some(inverse) = tokens.added.lock().unwrap().take() {
                        inverse.store(id, Ordering::Relaxed);
                    }
                }
            });
            self.history = Some(history);
        }
    }

    pub fn can_replay_history(&self, backward: bool) -> bool {
        !self.needs_resync
            && self.history.as_ref().is_some_and(|history| {
                if backward {
                    history.can_undo()
                } else {
                    history.can_redo()
                }
            })
    }

    /// Revert or restore one local history step and return its Yjs wire update.
    pub fn replay_history(&mut self, backward: bool) -> Result<Vec<u8>, CollaborationError> {
        self.replay_history_mapped(backward, |_, _, _| ())
            .map(|(packet, _)| packet)
    }

    pub(crate) fn replay_history_mapped<T>(
        &mut self,
        backward: bool,
        map: impl FnMut(Change, Range<usize>, &str) -> T,
    ) -> Result<(Vec<u8>, Vec<T>), CollaborationError> {
        self.history_tokens.replayed.store(0, Ordering::Relaxed);
        self.history_tokens.added.lock().unwrap().take();
        self.require_synced()?;
        if !self.can_replay_history(backward) {
            return Ok((Vec::new(), Vec::new()));
        }
        let packet = Arc::new(Mutex::new(Vec::new()));
        let listener = self
            .doc
            .observe_update_v1({
                let packet = Arc::clone(&packet);
                move |_, event| *packet.lock().unwrap() = event.update.clone()
            })
            .map_err(|_| CollaborationError::InvalidUpdate)?;
        let history = self.history.as_mut().unwrap();
        let changed = if backward {
            history.undo_blocking()
        } else {
            history.redo_blocking()
        };
        history.reset();
        drop(listener);
        if !changed {
            return Ok((Vec::new(), Vec::new()));
        }
        let changes = self.publish_observed_change(map)?;
        Ok((std::mem::take(&mut *packet.lock().unwrap()), changes))
    }
}

</collab:copy>

Exercise the skipped-item case rather than assuming that a stack peek predicts
Undo. Join two local insertions, add a separate newest action, then let a peer
delete that newest action. One Undo must skip it, report the older token and
leave the seed intact. Redo keeps the original token; an empty request clears
the last replay identity and branching gets a fresh identity.

<collab:copy id="editor-collaboration-history-test">
#[test]
fn history_tokens_follow_joined_actions_and_actual_skipped_replay() {
    let mut local = Collaboration::with_client_id(10);
    let mut peer = Collaboration::with_client_id(20);
    local.enable_local_history();
    let seed = peer.replace(&peer.snapshot(), 0..0, "z\r\n").unwrap();
    local.apply(&seed.update).unwrap();
    assert_eq!(local.history_token(true), 0);
    assert_eq!(local.replayed_history_token(), 0);
    let first = local.replace(&local.snapshot(), 0..0, "a").unwrap();
    peer.apply(&first.update).unwrap();
    let a = local.history_token(true);
    assert_ne!(a, 0);
    let joined = local
        .replace_in_history_group(&local.snapshot(), 1..1, "b", true)
        .unwrap();
    peer.apply(&joined.update).unwrap();
    assert_eq!(local.history_token(true), a);
    let second = local.replace(&local.snapshot(), 2..2, "c").unwrap();
    peer.apply(&second.update).unwrap();
    let c = local.history_token(true);
    assert_ne!(a, c);
    assert_ne!(c, 0);
    // The newest local action no longer has any live content to undo.
    let removed = peer.replace(&peer.snapshot(), 2..3, "").unwrap();
    local.apply(&removed.update).unwrap();
    assert_eq!(local.history_token(true), c);
    let undo = local.replay_history(true).unwrap();
    peer.apply(&undo).unwrap();
    assert_eq!(read(&local.snapshot()), "z\r\n");
    assert_eq!(local.replayed_history_token(), a);
    assert_eq!(local.history_token(false), a);
    let redo = local.replay_history(false).unwrap();
    peer.apply(&redo).unwrap();
    assert_eq!(read(&local.snapshot()), "abz\r\n");
    assert_eq!(local.replayed_history_token(), a);
    assert_eq!(local.history_token(true), a);
    assert!(local.snapshot().same_text(&peer.snapshot()));
    assert!(local.replay_history(false).unwrap().is_empty());
    assert_eq!(local.replayed_history_token(), 0);
    local.replay_history(true).unwrap();
    let branch = local.replace(&local.snapshot(), 0..0, "new").unwrap();
    assert!(!branch.update.is_empty());
    assert_ne!(local.history_token(true), a);
    assert_ne!(local.history_token(true), c);
    assert_eq!(local.history_token(false), 0);
}

</collab:copy>

Advance across retained text and newly inserted text. A deletion leaves the
cursor at the start of the removed range. Read and edit only the affected
ranges. Refuse formatting deltas and non-string embeds because the editor
stores source text. The Yrs event type can describe a one-code-unit string
embed in the same form as an inserted character, so that case is projected to
the equivalent character. The final UTF-16 length check detects values whose
projection would change Yrs offsets.

<collab:copy id="editor-collaboration-delta">
fn apply_delta<T>(
    buffer: &mut Buffer,
    delta: Vec<Delta>,
    mut map: impl FnMut(Change, Range<usize>, &str) -> T,
) -> Option<Vec<T>> {
    let mut changes = Vec::new();
    let mut cursor = 0_usize;
    for operation in delta {
        let source = buffer.snapshot();
        let start = source.utf16_to_byte(cursor)?;
        match operation {
            Delta::Retain(units, None) => {
                cursor = cursor.checked_add(units as usize)?;
                source.utf16_to_byte(cursor)?;
            }
            Delta::Deleted(units) => {
                let end = cursor.checked_add(units as usize)?;
                let byte_end = source.utf16_to_byte(end)?;
                let change = buffer.replace(&source, start..byte_end, "").ok()?;
                changes.push(map(change, cursor..end, ""));
            }
            Delta::Inserted(Out::Any(Any::String(text)), None) if !text.is_empty() => {
                let change = buffer.replace(&source, start..start, &text).ok()?;
                changes.push(map(change, cursor..cursor, &text));
                cursor = cursor.checked_add(text.encode_utf16().count())?;
            }
            _ => return None,
        }
    }
    Some(changes)
}

</collab:copy>

## Exercise the editor-facing protocol

Two actors replace and insert around emoji using byte ranges, then exchange
their Yjs updates. The receipt also checks reconnect from a state vector and a
round trip through a plain Y.Text configured like Hickory's rooms.
The grouped command checks late refusal, same-offset insertion order and a
peer edit made concurrently outside the command's ranges.

<collab:copy id="editor-collaboration-convergence-test">
#![cfg(feature = "collaboration")]

use hick_editor::{
    EditError, Snapshot,
    collaboration::{Affinity, Collaboration, CollaborationError},
};
use yrs::{
    Any, Doc, GetString, OffsetKind, Options, ReadTxn, StateVector, Text, Transact, Update,
    updates::decoder::Decode,
};

fn read(source: &Snapshot) -> String {
    source.chunks(0..source.len_bytes()).unwrap().collect()
}

#[test]
fn grouped_edits_refuse_partial_writes_and_converge_as_one_update() {
    let mut left = Collaboration::with_client_id(7);
    let mut right = Collaboration::with_client_id(9);
    let source = "a😀z\r\nsecond\r\n";
    let seed = left.replace(&left.snapshot(), 0..0, source).unwrap();
    right.apply(&seed.update).unwrap();
    let base = left.snapshot();
    let vector = left.state_vector().unwrap();
    for invalid in [[(0..1, "!"), (2..5, "split")], [(0..5, "!"), (1..5, "overlap")]] {
        assert_eq!(
            left.replace_many(&base, &invalid),
            Err(CollaborationError::Edit(EditError::InvalidRange))
        );
        assert!(base.same_revision(&left.snapshot()));
        assert_eq!(left.state_vector().unwrap(), vector);
    }
    assert!(left.replace_many(&base, &[(0..0, "")]).unwrap().is_empty());
    assert!(base.same_revision(&left.snapshot()));

    let second = source.find("second").unwrap();
    let group = left
        .replace_many(&base, &[(1..5, "é"), (second..second, "X"), (second..second, "Y")])
        .unwrap();
    assert_eq!(read(&left.snapshot()), "aéz\r\nXYsecond\r\n");
    assert_eq!(
        left.replace_many(&base, &[(0..1, "stale")]),
        Err(CollaborationError::Edit(EditError::StaleSnapshot))
    );

    let end = source.len();
    let concurrent = right.replace(&right.snapshot(), end..end, "🐝").unwrap();
    right.apply(&group).unwrap();
    left.apply(&concurrent.update).unwrap();
    assert_eq!(read(&right.snapshot()), "aéz\r\nXYsecond\r\n🐝");
    assert_eq!(read(&left.snapshot()), read(&right.snapshot()));
    assert!(right.apply(&group).unwrap().is_empty());
}

#[cfg(not(target_family = "wasm"))]
#[test]
fn local_undo_keeps_peer_text_between_the_reverted_characters() {
    let mut local = Collaboration::with_client_id(10);
    let mut peer = Collaboration::with_client_id(20);
    local.enable_local_history();
    let seed = peer.replace(&peer.snapshot(), 0..0, "🐝\r\n").unwrap();
    local.apply(&seed.update).unwrap();
    assert!(!local.can_replay_history(true));

    let first = local.replace(&local.snapshot(), 0..0, "a").unwrap();
    peer.apply(&first.update).unwrap();
    assert_eq!(read(&peer.snapshot()), "a🐝\r\n");
    let second = local
        .replace_in_history_group(&local.snapshot(), 1..1, "b", true)
        .unwrap();
    peer.apply(&second.update).unwrap();
    let interleaved = peer.replace(&peer.snapshot(), 1..1, "é").unwrap();
    local.apply(&interleaved.update).unwrap();
    let merged = local.snapshot();
    assert_eq!(read(&merged), "aéb🐝\r\n");

    let undo = local.replay_history(true).unwrap();
    peer.apply(&undo).unwrap();
    assert_eq!(read(&local.snapshot()), "é🐝\r\n");
    assert!(local.snapshot().same_text(&peer.snapshot()));
    assert!(local.replay_history(true).unwrap().is_empty());
    let redo = local.replay_history(false).unwrap();
    peer.apply(&redo).unwrap();
    assert_eq!(read(&local.snapshot()), "aéb🐝\r\n");
    assert!(local.snapshot().same_text(&peer.snapshot()));
}

#[test]
fn room_confirmation_requires_the_delete_set_as_well_as_clocks() {
    let mut local = Collaboration::with_client_id(10);
    let mut server = Collaboration::with_client_id(20);
    let seed = server.replace(&server.snapshot(), 0..0, "abc").unwrap();
    local.apply(&seed.update).unwrap();
    let before = local.state_vector().unwrap();
    let edit = local.replace(&local.snapshot(), 1..2, "").unwrap();
    assert_eq!(before, local.state_vector().unwrap());
    assert!(!local.history_confirmed_by(&server.update_since(&[]).unwrap()).unwrap());
    server.apply(&edit.update).unwrap();
    assert!(local.history_confirmed_by(&server.update_since(&[]).unwrap()).unwrap());
    assert!(!local.history_confirmed_by(&server.update_since(&before).unwrap()).unwrap());
}

#[test]
fn concurrent_actors_converge_and_sync_with_plain_y_text() {
    let mut left = Collaboration::new();
    let mut right = Collaboration::new();
    let seed = left.replace(&left.snapshot(), 0..0, "a😀z\r\n").unwrap();
    right.apply(&seed.update).unwrap();
    let old = left.snapshot();

    let a = left.replace(&old, 1..5, "é").unwrap();
    let b = right.replace(&right.snapshot(), 5..5, "🐾").unwrap();
    left.apply(&b.update).unwrap();
    right.apply(&a.update).unwrap();
    let merged = read(&left.snapshot());
    assert!(matches!(merged.as_str(), "aé🐾z\r\n" | "a🐾éz\r\n"));
    assert_eq!(read(&right.snapshot()), merged);
    assert_eq!(read(&old), "a😀z\r\n");
    assert!(matches!(
        left.replace(&old, 0..0, "stale"),
        Err(CollaborationError::Edit(EditError::StaleSnapshot))
    ));

    let mut fresh = Collaboration::new();
    fresh
        .apply(&left.update_since(&fresh.state_vector().unwrap()).unwrap())
        .unwrap();
    assert_eq!(read(&fresh.snapshot()), read(&left.snapshot()));

    // The standalone Y.Text uses the same source field and UTF-16 coordinates
    // as Hickory's existing collaboration rooms.
    let plain = Doc::with_options(Options {
        offset_kind: OffsetKind::Utf16,
        ..Options::default()
    });
    let text = plain.get_or_insert_text("source");
    let update = left.update_since(&[]).unwrap();
    plain
        .transact_mut()
        .apply_update(Update::decode_v1(&update).unwrap())
        .unwrap();
    assert_eq!(text.get_string(&plain.transact()), read(&left.snapshot()));
    let from_plain = {
        let mut txn = plain.transact_mut();
        text.insert(&mut txn, 4, "!");
        txn.encode_update_v1()
    };
    left.apply(&from_plain).unwrap();
    assert_eq!(read(&left.snapshot()), merged.replace('z', "!z"));
}

</collab:copy>

A later update can arrive before its predecessor. It should leave the current
snapshot readable until the missing history arrives. Replaying the same update
must leave the text unchanged.

<collab:copy id="editor-collaboration-delivery-test">
#[test]
fn out_of_order_and_duplicate_updates_keep_the_published_revision() {
    let mut actor = Collaboration::new();
    let a = actor
        .replace(&actor.snapshot(), 0..0, "a😀")
        .unwrap()
        .update;
    let b = actor.replace(&actor.snapshot(), 5..5, "b").unwrap().update;
    let mut replica = Collaboration::new();
    let initial = replica.snapshot();

    assert!(replica.apply(&b).unwrap().is_empty());
    assert_eq!(read(&replica.snapshot()), "");
    let changes = replica.apply(&a).unwrap();
    assert!(!changes.is_empty());
    assert_eq!(read(&replica.snapshot()), "a😀b");
    assert!(replica.apply(&b).unwrap().is_empty());
    assert_eq!(read(&initial), "");
    let current = replica.snapshot();
    assert!(replica.apply(&[255]).is_err());
    assert!(
        replica
            .replace(&current, 6..6, "")
            .unwrap()
            .update
            .is_empty()
    );
}

</collab:copy>

Send a transaction mixing source text with a non-text embed. No prefix of that
transaction should become visible, and an invalidated replica must refuse
further editing and synchronization.

<collab:copy id="editor-collaboration-recovery-test">
#[test]
fn incompatible_updates_never_publish_partial_source() {
    let mut replica = Collaboration::new();
    let host = Doc::new();
    let text = host.get_or_insert_text("source");
    text.insert(&mut host.transact_mut(), 0, "saved");
    replica
        .apply(&host.transact().encode_diff_v1(&StateVector::default()))
        .unwrap();
    let update = {
        let mut txn = host.transact_mut();
        text.insert(&mut txn, 0, "before ");
        text.insert_embed(&mut txn, 0, Any::Bool(true));
        txn.encode_update_v1()
    };

    assert_eq!(
        replica.apply(&update),
        Err(CollaborationError::IncompatibleSource)
    );
    assert_eq!(read(&replica.snapshot()), "saved");
    assert_eq!(
        replica.update_since(&[]),
        Err(CollaborationError::NeedsResync)
    );
    assert!(matches!(
        replica.replace(&replica.snapshot(), 0..0, "edit"),
        Err(CollaborationError::NeedsResync)
    ));
}

</collab:copy>


## Resolve other actors' positions after edits

Create a relative position against the exact displayed snapshot. Give it
left or right affinity so an insertion at the same gap puts the position on
the intended side. Send encoded anchors with ephemeral presence. A receiver
can defer drawing an anchor until the necessary history arrives. It resolves
the anchor only in the shared source field and at a valid scalar boundary.

<collab:copy id="editor-collaboration-anchor">
/// Which side of a gap keeps a presence position when another actor inserts there.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Affinity {
    Left,
    Right,
}

impl Collaboration {
    /// Encode a Yjs relative position for a source byte boundary. The host can
    /// send it as ephemeral presence separately from document updates.
    pub fn anchor(
        &self,
        base: &Snapshot,
        byte: usize,
        affinity: Affinity,
    ) -> Result<Vec<u8>, CollaborationError> {
        self.require_synced()?;
        if !self.buffer.is_current(base) {
            return Err(CollaborationError::Edit(EditError::StaleSnapshot));
        }
        let offset = base
            .byte_to_utf16(byte)
            .ok_or(CollaborationError::Edit(EditError::InvalidRange))?;
        let txn = self.doc.transact();
        let assoc = match affinity {
            Affinity::Left => Assoc::Before,
            Affinity::Right => Assoc::After,
        };
        let branch: &Branch = self.text.as_ref();
        let anchor = if affinity == Affinity::Right && offset == base.len_utf16() {
            StickyIndex::from_type(&txn, &self.text, assoc)
        } else {
            StickyIndex::at(&txn, BranchPtr::from(branch), offset as u32, assoc)
                .ok_or(CollaborationError::InvalidAnchor)?
        };
        Ok(anchor.encode_v1())
    }

    /// Resolve a peer's anchor against this replica. An anchor whose history
    /// has yet to arrive has no current position.
    pub fn resolve_anchor(&self, anchor: &[u8]) -> Result<Option<usize>, CollaborationError> {
        self.require_synced()?;
        let anchor =
            StickyIndex::decode_v1(anchor).map_err(|_| CollaborationError::InvalidAnchor)?;
        let txn = self.doc.transact();
        let Some(offset) = anchor.get_offset(&txn) else {
            return Ok(None);
        };
        let branch: &Branch = self.text.as_ref();
        if offset.branch != BranchPtr::from(branch) {
            return Err(CollaborationError::InvalidAnchor);
        }
        self.buffer
            .current
            .utf16_to_byte(offset.index as usize)
            .map(Some)
            .ok_or(CollaborationError::InvalidAnchor)
    }
}
</collab:copy>


## Check the JavaScript wire format and relative positions

This fixed update pair was emitted by an actual JavaScript Yjs document with
client ID 42. Testing those bytes keeps the wire check reproducible without
requiring a Node installation for Cargo tests.

<collab:copy id="editor-collaboration-wire-test">
#[test]
fn consumes_updates_emitted_by_javascript_yjs() {
    // Yjs 13.6.32. Client 42 populated 'source', then replaced the
    // emoji at UTF-16 [1, 3) with é inside one transaction.
    let seed = [
        1, 1, 42, 0, 4, 1, 6, 115, 111, 117, 114, 99, 101, 10, 65, 240, 159, 152, 128, 13, 10, 101,
        110, 100, 0,
    ];
    let replace = [1, 1, 42, 8, 196, 42, 2, 42, 3, 2, 195, 169, 1, 42, 1, 1, 2];
    let mut editor = Collaboration::new();

    editor.apply(&seed).unwrap();
    assert_eq!(read(&editor.snapshot()), "A😀\r\nend");
    editor.apply(&replace).unwrap();
    assert_eq!(read(&editor.snapshot()), "Aé\r\nend");
}

</collab:copy>


A peer can receive a caret before the corresponding source. Verify that the
same reported position resolves to opposite sides of a concurrent insertion
according to affinity, even immediately after a supplementary character.

<collab:copy id="editor-collaboration-anchor-test">
#[test]
fn presence_follows_concurrent_inserts_and_waits_for_unknown_history() {
    let mut sender = Collaboration::new();
    let seed = sender.replace(&sender.snapshot(), 0..0, "a😀z").unwrap();
    let source = sender.snapshot();
    let left = sender.anchor(&source, 5, Affinity::Left).unwrap();
    let right = sender.anchor(&source, 5, Affinity::Right).unwrap();
    let end = sender.anchor(&source, 6, Affinity::Right).unwrap();
    assert_eq!(sender.resolve_anchor(&left), Ok(Some(5)));
    assert_eq!(sender.resolve_anchor(&right), Ok(Some(5)));

    let mut receiver = Collaboration::new();
    assert_eq!(receiver.resolve_anchor(&left), Ok(None));
    receiver.apply(&seed.update).unwrap();
    receiver.replace(&receiver.snapshot(), 5..5, "é").unwrap();
    assert_eq!(receiver.resolve_anchor(&left), Ok(Some(5)));
    assert_eq!(receiver.resolve_anchor(&right), Ok(Some(7)));
    assert_eq!(receiver.resolve_anchor(&end), Ok(Some(8)));
}
</collab:copy>

<collab:file path="crates/hick-editor/src/collaboration.rs"><collab:paste select="#editor-collaboration-replica"/><collab:paste select="#editor-collaboration-local"/><collab:paste select="#editor-collaboration-merge"/><collab:paste select="#editor-collaboration-history"/><collab:paste select="#editor-collaboration-delta"/><collab:paste select="#editor-collaboration-anchor"/></collab:file>
<collab:file path="crates/hick-editor/tests/collaboration.rs"><collab:paste select="#editor-collaboration-convergence-test"/><collab:paste select="#editor-collaboration-history-test"/><collab:paste select="#editor-collaboration-delivery-test"/><collab:paste select="#editor-collaboration-recovery-test"/><collab:paste select="#editor-collaboration-wire-test"/><collab:paste select="#editor-collaboration-anchor-test"/></collab:file>

Run the focused witness with
`cargo test --locked -p hick-editor --features collaboration --test collaboration`.
Hosts still need to connect their transport, participant presence and per-actor
undo. The witness checks two Rust replicas, a plain Y.Text and updates emitted
by JavaScript Yjs.

</collab:doc>
