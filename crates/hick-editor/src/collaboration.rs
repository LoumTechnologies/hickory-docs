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
